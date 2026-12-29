/* SPDX-License-Identifier: GPL-3.0-only
 * Recover the MMI's USB host stack after a QNX io-usb bulk hang.
 * Adapted from wdijahah/bmw-cic-mmi cpl/src/cic/usb_recover_qnx.c (GPL-3.0-only).
 * The A8 D4 MMI uses the same NXP ISP1561 (1131:1561 OHCI x2, 1131:1562 EHCI). */
#define _POSIX_C_SOURCE 200112L
#define _QNX_SOURCE 1
#include "../include/usb_recover_qnx.h"

#ifdef __QNXNTO__
#include <devctl.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <process.h>
#include <sched.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/procfs.h>
#include <hw/pci.h>

#define IO_USB "/sbin/io-usb"
#define IO_USB_DEV "/dev/io-usb/io-usb"
#define HANG_MARKER "/dev/shmem/mmi-carplay-usb-hang"
#define GONE_WAIT_MS 20000
#define HC_VENDOR 0x1131u
#define PCI_CMD 0x04
#define PCI_BAR0 0x10
#define PCI_CMD_MEM 2u
#define PCI_CMD_MASTER 4u

static const struct hc { unsigned device, index; const char *name; } kHc[3] = {
    {0x1561, 0, "OHCI 0"}, {0x1561, 1, "OHCI 1"}, {0x1562, 0, "EHCI"}
};
static void sleep_ms(int ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}
static int io_usb_pid(void)
{
    DIR *d = opendir("/proc");
    struct dirent *e;
    int found = 0;
    if (!d) return -1;
    while (!found && (e = readdir(d)) != NULL) {
        int pid = atoi(e->d_name), fd;
        char path[40];
        union { procfs_debuginfo i; char room[1100]; } u;
        if (pid <= 1) continue;
        snprintf(path, sizeof(path), "/proc/%d/as", pid);
        if ((fd = open(path, O_RDONLY)) < 0) continue;
        memset(&u, 0, sizeof(u));
        if (devctl(fd, DCMD_PROC_MAPDEBUG_BASE, &u, sizeof(u), NULL) == EOK) {
            const char *s;
            u.room[sizeof(u) - 1] = 0;
            s = strrchr(u.i.path, '/');
            if (!strcmp(s ? s + 1 : u.i.path, "io-usb")) found = pid;
        }
        close(fd);
    }
    closedir(d);
    return found;
}
static int wait_gone(int pid, int ms)
{
    int t;
    for (t = 0; t < ms; t += 50) {
        if (access(IO_USB_DEV, F_OK) != 0 &&
            ((kill(pid, 0) != 0 && errno == ESRCH) || (t % 1000 == 950 && io_usb_pid() == 0)))
            return 1;
        sleep_ms(50);
    }
    return 0;
}

struct hc_at { unsigned bus, devfunc; uint32_t cmd, bar; };
static int hc_find(const struct hc *h, struct hc_at *a)
{
    memset(a, 0, sizeof(*a));
    if (pci_find_device(h->device, HC_VENDOR, h->index, &a->bus, &a->devfunc) != PCI_SUCCESS)
        return -1;
    if (pci_read_config32(a->bus, a->devfunc, PCI_CMD, 1, &a->cmd) != PCI_SUCCESS ||
        pci_read_config32(a->bus, a->devfunc, PCI_BAR0, 1, &a->bar) != PCI_SUCCESS)
        return -1;
    return 0;
}
static int hc_command(const struct hc_at *a, uint32_t cmd)
{
    uint16_t v = (uint16_t)cmd;
    return pci_write_config16(a->bus, a->devfunc, PCI_CMD, 1, &v) == PCI_SUCCESS ? 0 : -1;
}
static volatile uint32_t *hc_map(const struct hc_at *a)
{
    void *p;
    if (!(a->cmd & PCI_CMD_MEM) || (a->bar & 1) || !(a->bar & ~0xfu) || a->bar == 0xffffffffu)
        return NULL;
    p = mmap_device_memory(NULL, 0x100, PROT_READ | PROT_WRITE | PROT_NOCACHE, 0, a->bar & ~0xfu);
    return p == MAP_FAILED ? NULL : (volatile uint32_t *)p;
}
static void hc_unmap(volatile uint32_t *r)
{
    munmap_device_memory((void *)r, 0x100);
}
#define USBCMD 0
#define USBSTS 1
#define USBINTR 2
#define FRINDEX 3
#define PERIODICLISTBASE 5
#define ASYNCLISTADDR 6
#define CONFIGFLAG 0x10
#define PORTSC 0x11
#define CMD_RUN 0x1u
#define CMD_FULL_RESET 0x2u
#define CMD_LISTS 0x30u
#define CMD_DOORBELL 0x40u
#define CMD_LIGHT_RESET 0x80u
#define CMD_KEEP 0x00ff0b00u
#define USBSTS_ADVANCE 0x20u
#define USBSTS_HCH 0x1000u
#define USBSTS_LISTS 0xc000u
#define INTR_DRIVER 0x33u
#define PORT_CONNECTED 0x1u
#define PORT_ENABLED 0x4u
#define PORT_CHANGES 0x2au
#define PORT_POWER 0x1000u
#define PORT_OWNER 0x2000u
#define HCS_PPC 0x10u
static unsigned ehci_ports(volatile uint32_t *r);
static int reg_wait(volatile uint32_t *reg, uint32_t mask, uint32_t want, int ms)
{
    int t;
    for (t = 0; (*reg & mask) != want; t += 5) {
        if (t >= ms) return -1;
        sleep_ms(5);
    }
    return 0;
}
static int ehci_walks(volatile uint32_t *r, unsigned op)
{
    int ok;
    r[op + USBCMD] |= CMD_DOORBELL;
    ok = reg_wait(&r[op + USBCMD], CMD_DOORBELL, 0, 100) == 0;
    r[op + USBSTS] = USBSTS_ADVANCE;
    return ok;
}
static int ehci_stuck_locked(volatile uint32_t *r, unsigned op)
{
    if (!(r[op + CONFIGFLAG] & 1)) return 0;
    if (r[op + USBSTS] & USBSTS_HCH) return 1;
    return (r[op + USBCMD] & CMD_DOORBELL) && reg_wait(&r[op + USBCMD], CMD_DOORBELL, 0, 50) != 0;
}
/* Stop, reset (light or full HCRESET), restore lists and ports as devu-ehci does. */
static int ehci_start_over(volatile uint32_t *r, unsigned op, uint32_t bit, uint32_t was, uint32_t head,
                           uint32_t frames)
{
    volatile uint32_t *cmd = &r[op + USBCMD], *sts = &r[op + USBSTS], *port = &r[op + PORTSC];
    uint32_t ports[4] = {0}, run = (was & CMD_KEEP) | CMD_RUN;
    unsigned i, n = ehci_ports(r);
    int t, halted, cleared, ok;
    for (i = 0; i < n; i++) ports[i] = port[i] & (PORT_POWER | PORT_OWNER);
    r[op + USBINTR] = 0;
    *cmd = was & ~(CMD_RUN | CMD_LISTS | CMD_DOORBELL);
    halted = reg_wait(sts, USBSTS_HCH, USBSTS_HCH, 1000) == 0;
    *cmd = bit;
    cleared = reg_wait(cmd, bit, 0, 1000) == 0;
    r[op + PERIODICLISTBASE] = frames | 2;
    r[op + ASYNCLISTADDR] = head;
    *cmd = run;
    if (bit == CMD_FULL_RESET) {
        r[op + CONFIGFLAG] = 1;
        for (i = 0; i < n; i++)
            port[i] = (port[i] & ~(PORT_CHANGES | PORT_POWER | PORT_OWNER)) | ports[i];
    }
    ok = reg_wait(sts, USBSTS_HCH, 0, 1000) == 0;
    for (t = 0; t < 100; t++) {
        *cmd = run | CMD_LISTS;
        sleep_ms(10);
        if ((*cmd & CMD_LISTS) == CMD_LISTS && (*sts & USBSTS_LISTS) == USBSTS_LISTS) break;
    }
    ok = ok && t < 100 && ehci_walks(r, op);
    printf("usb_recover: EHCI %s ok=%d USBCMD=%08x USBSTS=%08x\n",
           bit == CMD_FULL_RESET ? "full_reset" : "light_reset", ok, (unsigned)*cmd, (unsigned)*sts);
    return ok;
}
static int ehci_revive_locked(volatile uint32_t *r, unsigned op, int full)
{
    volatile uint32_t *cmd = &r[op + USBCMD];
    uint32_t head = r[op + ASYNCLISTADDR] & ~0x1fu;
    uint32_t frames = r[op + PERIODICLISTBASE] & ~0xfffu, was = *cmd;
    int ok;
    if (!(r[op + CONFIGFLAG] & 1)) return -1;
    if (!head || !frames) { fprintf(stderr, "usb_recover: EHCI lists not found\n"); return -1; }
    if (!full && !(*cmd & CMD_RUN) && !ehci_stuck_locked(r, op) && ehci_walks(r, op)) return 0;
    ok = !full && ehci_start_over(r, op, CMD_LIGHT_RESET, was, head, frames);
    if (!ok) ok = ehci_start_over(r, op, CMD_FULL_RESET, was, head, frames);
    r[op + USBINTR] = (*cmd & CMD_DOORBELL) ? INTR_DRIVER & ~USBSTS_ADVANCE : INTR_DRIVER;
    return ok ? 1 : -1;
}
static unsigned ehci_op(volatile uint32_t *r)
{
    unsigned op = (r[0] & 0xff) / 4;
    return op < 4 || op > 0x20 / 4 ? 0 : op;
}
static unsigned ehci_ports(volatile uint32_t *r)
{
    unsigned n = r[1] & 0xf;
    return n > 4 ? 4 : n;
}
static volatile uint32_t *ehci_open(int *pci, unsigned *op)
{
    struct hc_at a;
    volatile uint32_t *r = NULL;
    if ((*pci = pci_attach(0)) == -1) {
        fprintf(stderr, "usb_recover: EHCI pci_attach errno %d\n", errno);
        return NULL;
    }
    if (hc_find(&kHc[2], &a) == 0 && (r = hc_map(&a)) != NULL && !(*op = ehci_op(r))) {
        hc_unmap(r);
        r = NULL;
    }
    if (!r) {
        fprintf(stderr, "usb_recover: EHCI registers not mapped\n");
        pci_detach((unsigned)*pci);
    }
    return r;
}
static void ehci_close(volatile uint32_t *r, int pci)
{
    hc_unmap(r);
    pci_detach((unsigned)pci);
}
int mmi_ehci_connected(void)
{
    volatile uint32_t *r;
    unsigned op = 0, i;
    int pci, found = 0;
    if (!(r = ehci_open(&pci, &op))) return -1;
    for (i = 0; i < ehci_ports(r); i++)
        if (r[op + PORTSC + i] & PORT_CONNECTED) found = 1;
    ehci_close(r, pci);
    return found;
}
int mmi_ehci_port_cycle(void)
{
    volatile uint32_t *r;
    unsigned op = 0, i, t, cut = 0;
    int pci, rc = -1, stuck;
    if (!(r = ehci_open(&pci, &op))) return -1;
    if (!(r[1] & HCS_PPC)) {
        fprintf(stderr, "usb_recover: EHCI cannot switch port power (HCSPARAMS %08x)\n", (unsigned)r[1]);
        ehci_close(r, pci);
        return -1;
    }
    stuck = ehci_stuck_locked(r, op);
    printf("usb_recover: EHCI state USBCMD=%08x USBSTS=%08x stuck=%d\n",
           (unsigned)r[op + USBCMD], (unsigned)r[op + USBSTS], stuck);
    for (i = 0; i < ehci_ports(r); i++) {
        uint32_t v = r[op + PORTSC + i];
        if (v & PORT_OWNER ? (stuck || 1) : (v & PORT_CONNECTED) != 0) {
            r[op + PORTSC + i] = v & ~(PORT_CHANGES | PORT_POWER | PORT_OWNER);
            cut |= 1u << i;
        }
    }
    if (!cut) {
        fprintf(stderr, "usb_recover: EHCI nothing connected to power-cycle\n");
        (void)ehci_revive_locked(r, op, 1);
    } else {
        sleep_ms(1000);
        /* Ports unpowered and nothing of ours attached: reset the controller async schedule. */
        (void)ehci_revive_locked(r, op, 1);
    }
    for (i = 0; i < ehci_ports(r); i++) {
        volatile uint32_t *port = &r[op + PORTSC + i];
        uint32_t off;
        if (!(cut & 1u << i)) continue;
        off = *port;
        for (t = 0; t < 5; t++) {
            uint32_t v = *port;
            if (!(v & PORT_POWER)) *port = (v & ~PORT_CHANGES) | PORT_POWER;
            sleep_ms(20);
        }
        printf("usb_recover: EHCI port %u off=%08x on=%08x\n", i, (unsigned)off, (unsigned)*port);
        if (!(off & PORT_POWER) && (*port & PORT_POWER)) rc = 0;
    }
    ehci_close(r, pci);
    return rc;
}
static void hc_quiet(void)
{
    struct hc_at a;
    int i;
    for (i = 0; i < 3; i++) {
        volatile uint32_t *r;
        unsigned op;
        if (hc_find(&kHc[i], &a) != 0 || !(r = hc_map(&a))) continue;
        if (kHc[i].device != 0x1562)
            r[0x14 / 4] = 0x80000000u;
        else if ((op = ehci_op(r)) != 0)
            r[op + USBINTR] = 0;
        hc_unmap(r);
    }
}
static int hc_master_off(void)
{
    struct hc_at a;
    int i, rc = 0;
    for (i = 0; i < 3; i++)
        if (hc_find(&kHc[i], &a) != 0 || hc_command(&a, a.cmd & ~PCI_CMD_MASTER) != 0) {
            fprintf(stderr, "usb_recover: %s bus mastering not turned off\n", kHc[i].name);
            rc = -1;
        }
    return rc;
}
static int hc_reset_all(void)
{
    struct hc_at a;
    int i, t, rc = 0;
    for (i = 0; i < 3; i++) {
        volatile uint32_t *r;
        int ok = 0, found = hc_find(&kHc[i], &a) == 0;
        if (found && !(a.cmd & PCI_CMD_MEM) && hc_command(&a, a.cmd | PCI_CMD_MEM) == 0)
            a.cmd |= PCI_CMD_MEM;
        if (found && (r = hc_map(&a)) != NULL) {
            int ehci = kHc[i].device == 0x1562;
            unsigned reg = ehci ? (r[0] & 0xff) / 4 : 0x08 / 4;
            uint32_t bit = ehci ? 2 : 1;
            if (ehci) r[reg] = r[reg] & ~1u;
            sleep_ms(5);
            r[reg] = bit;
            for (t = 0; t < 50 && (r[reg] & bit); t++) sleep_ms(5);
            ok = !(r[reg] & bit);
            hc_unmap(r);
        }
        if (!ok) {
            fprintf(stderr, "usb_recover: %s reset failed\n", kHc[i].name);
            rc = -1;
        }
    }
    return rc;
}
int mmi_iousb_stop(void)
{
    int pid = io_usb_pid(), h, rc = 0;
    if (pid < 0) {
        fprintf(stderr, "usb_recover: cannot search /proc errno %d\n", errno);
        return -1;
    }
    if (pid == 0) printf("usb_recover: io-usb does not run\n");
    if ((h = pci_attach(0)) == -1) {
        fprintf(stderr, "usb_recover: pci_attach errno %d; io-usb left as is\n", errno);
        return -1;
    }
    if (hc_master_off() != 0) {
        rc = -1;
    } else if (pid > 0) {
        hc_quiet();
        if (kill(pid, SIGKILL) != 0 && errno != ESRCH) {
            fprintf(stderr, "usb_recover: SIGKILL io-usb(%d) errno %d\n", pid, errno);
            rc = -1;
        } else if (!wait_gone(pid, GONE_WAIT_MS)) {
            fprintf(stderr, "usb_recover: io-usb(%d) not gone after %d ms\n", pid, GONE_WAIT_MS);
            rc = -2;
        }
    }
    if (rc == 0) {
        if (hc_reset_all() == 0) printf("usb_recover: io-usb gone, controllers reset\n");
        else rc = -2;
    }
    pci_detach((unsigned)h);
    return rc;
}
int mmi_iousb_start(void)
{
    static char *const argv[] = {IO_USB, "-c", "-d", "ehci", "-d", "ohci",
                                 "pindex=0,dis_sf,pindex=1,dis_sf", NULL};
    static char *const envp[] = {"PATH=/proc/boot:/bin:/usr/bin:/sbin:/usr/sbin",
                                 "LD_LIBRARY_PATH=/proc/boot:/lib:/usr/lib:/lib/dll", NULL};
    struct inheritance in;
    int fds[3], null, pid, t;
    for (t = 0; access(IO_USB_DEV, F_OK) == 0; t++) {
        if (t == 20) {
            fprintf(stderr, "usb_recover: %s still present; io-usb not started\n", IO_USB_DEV);
            return -1;
        }
        sleep_ms(100);
    }
    if ((null = open("/dev/null", O_RDWR)) < 0) {
        fprintf(stderr, "usb_recover: /dev/null errno %d\n", errno);
        return -1;
    }
    fds[0] = fds[1] = fds[2] = null;
    memset(&in, 0, sizeof(in));
    in.flags = SPAWN_EXPLICIT_SCHED | SPAWN_SETSID | SPAWN_SETSIGMASK | SPAWN_SETSIGDEF | SPAWN_NOZOMBIE;
    in.policy = SCHED_RR;
    in.param.sched_priority = 10;
    sigemptyset(&in.sigmask);
    sigfillset(&in.sigdefault);
    pid = spawn(IO_USB, 3, fds, &in, argv, envp);
    if (pid == -1) {
        fprintf(stderr, "usb_recover: spawn %s errno %d\n", IO_USB, errno);
        close(null);
        return -1;
    }
    close(null);
    for (t = 0; t < 80; t++) {
        if (access(IO_USB_DEV, F_OK) == 0) {
            printf("usb_recover: io-usb started pid=%d after %d ms\n", pid, t * 100);
            return 0;
        }
        sleep_ms(100);
    }
    fprintf(stderr, "usb_recover: io-usb pid=%d not up in 8 s\n", pid);
    return -1;
}
void mmi_usb_mark_hang(void)
{
    int fd = open(HANG_MARKER, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
        (void)write(fd, "hang\n", 5);
        close(fd);
    }
}
int mmi_usb_recover_prepare(void)
{
    if (access(HANG_MARKER, F_OK) != 0) return 0;
    printf("usb_recover=begin marker=%s\n", HANG_MARKER);
    if (mmi_ehci_port_cycle() == 0) {
        sleep_ms(4000);
        unlink(HANG_MARKER);
        printf("usb_recover=port_cycle_ok connected=%d\n", mmi_ehci_connected());
        return 1;
    }
    printf("usb_recover=port_cycle_failed try_iousb_restart\n");
    if (mmi_iousb_stop() == 0 && mmi_iousb_start() == 0) {
        sleep_ms(4000);
        unlink(HANG_MARKER);
        printf("usb_recover=iousb_restart_ok connected=%d\n", mmi_ehci_connected());
        return 1;
    }
    fprintf(stderr, "usb_recover=failed marker_kept\n");
    return -1;
}
#else
void mmi_usb_mark_hang(void) {}
int mmi_usb_recover_prepare(void) { return 0; }
int mmi_ehci_connected(void) { return -1; }
int mmi_ehci_port_cycle(void) { return -1; }
int mmi_iousb_stop(void) { return -1; }
int mmi_iousb_start(void) { return -1; }
#endif
