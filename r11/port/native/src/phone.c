/* SPDX-License-Identifier: GPL-3.0-only */
#define _POSIX_C_SOURCE 200112L
#include "../include/cp_phone.h"
#include "../include/usb_recover_qnx.h"
#include "protocol/usbmux_host.h"
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
struct cp_phone {
    mmi_mux_host host;struct cp_usb *usb;unsigned streams,live_events;
    mmi_mux_connection_handle service;uint32_t sequence;uint64_t last;
    unsigned char rxbuf[65536];size_t rx_head,rx_tail,rx_count;
    pthread_mutex_t rx_lock;int rx_lock_init;volatile int rx_stop,rx_error;
    int rx_thread_started;pthread_t rx_thread;
};
struct connection { struct cp_phone *phone;mmi_mux_connection_handle handle; };
static uint64_t now(void)
{ struct timespec t;if (clock_gettime(CLOCK_MONOTONIC,&t)) return 0;return (uint64_t)t.tv_sec*1000+(unsigned)t.tv_nsec/1000000; }
static uint32_t left(struct cp_phone *p,uint64_t start,uint32_t timeout)
{ uint64_t t=now();if (!t || t<p->last || t<start || t-start>=timeout) return 0;p->last=t;return timeout-(uint32_t)(t-start); }
static int dbg_tx_count, dbg_rx_count;
static void *rx_worker(void *arg)
{
    struct cp_phone *p=arg;unsigned char b[512];
    while (!p->rx_stop) {
        size_t n=0,i,lim;int rc=cp_usb_read(p->usb,b,sizeof b,&n,100);
        if (rc<0) { p->rx_error=1;break; }
        if (!n) continue;
        if (dbg_rx_count<80) {
            lim=n<160?n:160;
            printf("USB_RX n=%lu hex=",(unsigned long)n);
            for(i=0;i<lim;i++)printf("%02x",(unsigned)b[i]);
            if(lim<n)printf("...");
            putchar('\n');fflush(stdout);dbg_rx_count++;
        }
        pthread_mutex_lock(&p->rx_lock);
        if (n>sizeof(p->rxbuf)-p->rx_count) n=sizeof(p->rxbuf)-p->rx_count;
        for (i=0;i<n;i++) { p->rxbuf[p->rx_tail]=b[i];p->rx_tail=(p->rx_tail+1)%sizeof(p->rxbuf); }
        p->rx_count+=n;
        pthread_mutex_unlock(&p->rx_lock);
    }
    return NULL;
}
static size_t rx_pop(struct cp_phone *p,unsigned char *out,size_t cap)
{
    size_t n,i;
    pthread_mutex_lock(&p->rx_lock);
    n=p->rx_count<cap?p->rx_count:cap;
    for (i=0;i<n;i++) { out[i]=p->rxbuf[p->rx_head];p->rx_head=(p->rx_head+1)%sizeof(p->rxbuf); }
    p->rx_count-=n;
    pthread_mutex_unlock(&p->rx_lock);
    return n;
}
static int send_usb(void *p,const uint8_t *data,size_t length,uint32_t timeout)
{
    struct cp_phone *phone=p;
    int rc;
    if(dbg_tx_count<32){
        size_t i,lim=length<160?length:160;
        printf("USB_TX n=%lu hex=",(unsigned long)length);
        for(i=0;i<lim;i++)printf("%02x",(unsigned)data[i]);
        if(lim<length)printf("...");
        putchar('\n');fflush(stdout);dbg_tx_count++;
    }
    errno=0;
    { uint64_t t0=now(); rc=cp_usb_write(phone->usb,data,length,timeout); uint64_t t1=now();
      if (length==254 || (t1>=t0 && t1-t0>50))
          printf("usb_tx_done t=%lu dt=%lu len=%lu rc=%d\n",(unsigned long)t1,(unsigned long)(t1>=t0?t1-t0:0),(unsigned long)length,rc); }
    if (rc && errno==ETIMEDOUT) {
        printf("usb_tx_retryable t=%lu len=%lu\n",(unsigned long)now(),(unsigned long)length);
        return MMI_MUX_HOST_TIMEOUT;
    }
    if (rc) fprintf(stderr,"usbmux_bulk_write_failed bytes=%lu result=%d\n",(unsigned long)length,rc);
    return rc;
}
static void mux_diagnostic(void *context,const char *event,uint32_t a,uint32_t b)
{
    struct cp_phone *p=context;
    if (!strncmp(event,"mux.live.",9) && p->live_events<48) {
        ++p->live_events;
        if (!strcmp(event,"mux.live.ready"))
            printf("mux_live=ready window_bytes=%lu outstanding_bytes=%lu\n",(unsigned long)a,(unsigned long)b);
        else if (!strcmp(event,"mux.live.tx"))
            printf("mux_live=tx bytes=%lu prior_bytes=%lu\n",(unsigned long)a,(unsigned long)b);
        else if (!strcmp(event,"mux.live.ack"))
            printf("mux_live=ack bytes=%lu outstanding_bytes=%lu\n",(unsigned long)a,(unsigned long)b);
    }
    if (!strcmp(event,"mux.pair.window"))
        printf("pair_peer_window_bytes=%lu send_budget_ms=%lu\n",(unsigned long)a,(unsigned long)b);
    if (!strcmp(event,"mux.pair.segment"))
        printf("pair_tx_bytes=%lu write_remaining=%lu\n",(unsigned long)a,(unsigned long)b);
    if (!strcmp(event,"mux.conn.ack_timeout"))
        fprintf(stderr,"mux_ack_timeout=1 port=%lu outstanding_bytes=%lu\n",(unsigned long)a,(unsigned long)b);
    if (!strcmp(event,"mux.conn.reply_ack"))
        printf("pair_ack_remaining_ms=%lu\n",(unsigned long)b);
    if (!strcmp(event,"mux.host.error") || !strcmp(event,"mux.host.state") || !strcmp(event,"mux.conn.error"))
        fprintf(stderr,"%s a=%lu b=%lu\n",event,(unsigned long)a,(unsigned long)b);
}
static void close_usb(void *p)
{
    struct cp_phone *phone=p;
    phone->rx_stop=1;
    if (phone->rx_thread_started) { pthread_join(phone->rx_thread,NULL);phone->rx_thread_started=0; }
    if (phone->usb) cp_usb_close(phone->usb);
    phone->usb=NULL;
    if (phone->rx_lock_init) { pthread_mutex_destroy(&phone->rx_lock);phone->rx_lock_init=0; }
}
static int pump(struct cp_phone *p,uint64_t start,uint32_t timeout)
{
    unsigned char b[8192];size_t n=0;uint32_t remaining=left(p,start,timeout);
    uint64_t t0;
    if (!remaining) return -2;if (remaining>250) remaining=250;
    t0=now();
    for (;;) {
        n=rx_pop(p,b,sizeof b);
        if (n) break;
        if (p->rx_error) {
            fprintf(stderr,"usbmux_bulk_read_failed result=-1\n");
            p->last=now();if(!p->last)return -1;
            mmi_mux_host_transport_failed(&p->host,p->last);return -1;
        }
        { uint64_t t=now();
          if (!t) return -1;
          if (t>=t0 && t-t0>=remaining) break; }
        { struct timespec d={0,1000000L};nanosleep(&d,NULL); }
    }
    p->last=now();if (!p->last || p->last<start) return -1;
    if (n && mmi_mux_host_feed(&p->host,b,n,p->last)<0) return -1;
    if (mmi_mux_host_tick(&p->host,p->last)<0) return -1;
    return 0;
}
static int pair_begin(void *context,uint64_t until)
{
    struct connection *c=context;
    int rc=mmi_mux_host_begin_pair(&c->phone->host,c->handle,now(),until);
    if (rc==MMI_MUX_HOST_TIMEOUT) return MMI_LD_TIMEOUT;
    return rc?MMI_LD_IO:MMI_LD_OK;
}
static int pair_sent(void *context,uint32_t remaining)
{
    struct connection *c=context;
    uint32_t window=remaining>60000u?60000u:remaining;
    int rc=mmi_mux_host_wait_reply_ack(&c->phone->host,c->handle,now(),window);
    if (rc) return rc==MMI_MUX_HOST_TIMEOUT?MMI_LD_TIMEOUT:MMI_LD_IO;
    printf("pair_reply_window_ms=%lu ack_required=1\n",(unsigned long)window);
    return 0;
}
/* Only a short polling deadline is retryable on a live service. A failed
 * mux connection cannot make progress by retrying the same TLS write. */
static int stream_failure(struct connection *c,int rc)
{
    struct cp_phone *p=c->phone;
    if (rc!=MMI_MUX_HOST_TIMEOUT) return -1;
    if (p->service.generation && p->service.slot==c->handle.slot &&
        p->service.generation==c->handle.generation) return -1;
    return -2;
}
static ptrdiff_t receive_stream(void *context,uint8_t *data,size_t length,uint32_t timeout)
{
    struct connection *c=context;struct cp_phone *p=c->phone;uint64_t start=now();size_t n;int rc;
    if (!data || !length || !timeout || timeout>300000 || !start) return -1;
    for (;;) {
        n=0;rc=mmi_mux_host_receive(&p->host,c->handle,data,length,&n,now());
        if (n) { (void)pump(p,now(),2); return (ptrdiff_t)n; }
        if (rc==MMI_MUX_HOST_EOF) return 0;if (rc<0) { fprintf(stderr,"mux_stream_receive_error=%d\n",rc);return stream_failure(c,rc); }
        rc=pump(p,start,timeout);if (rc) return rc;
    }
}
static ptrdiff_t send_stream(void *context,const uint8_t *data,size_t length,uint32_t timeout)
{
    struct connection *c=context;struct cp_phone *p=c->phone;uint64_t start=now(),retry_until;size_t n;int rc,retries=0;
    if (!data || !length || !timeout || timeout>300000 || !start) return -1;
    retry_until=start+(timeout>30000u?timeout:30000u);
    for (;;) {
        { int dr=pump(p,now(),2); if (dr<0) return -1; }
        n=0;rc=mmi_mux_host_send(&p->host,c->handle,data,length,&n,now());
        if (rc==MMI_MUX_HOST_TIMEOUT) {
            uint64_t t=now();
            if (!t || t>=retry_until) { fprintf(stderr,"mux_stream_send_timeout retries=%d\n",retries);mmi_usb_mark_hang();return -1; }
            if (retries++<8) printf("mux_send_retry=%d\n",retries);
            /* Pump RX/ACK between OUT attempts; this is what unblocks a
             * phone that stopped draining OUT while we did not process IN. */
            rc=pump(p,t,100); if (rc<0) return -1;
            continue;
        }
        if (rc<0) { fprintf(stderr,"mux_stream_send_error=%d\n",rc);return stream_failure(c,rc); }if (n) return (ptrdiff_t)n;
        rc=pump(p,start,timeout);if (rc) return rc;
    }
}
static uint64_t clock_stream(void *context) { (void)context;return now(); }
static void close_stream(void *context)
{
    struct connection *c=context;
    mmi_mux_host_connection_abort(&c->phone->host,c->handle,now());
    mmi_mux_host_connection_release(&c->phone->host,c->handle);
    --c->phone->streams;memset(c,0,sizeof(*c));free(c);
}
struct cp_phone *cp_phone_open(const struct cp_usb_info *info,char *error,size_t capacity)
{
    struct cp_phone *p=calloc(1,sizeof(*p));mmi_mux_host_transport t;uint64_t start;
    if (!p) { if (capacity && error) error[0]=0;return NULL; }
    p->usb=cp_usb_open(info,error,capacity);if (!p->usb) { free(p);return NULL; }
    puts("usbmux_pipes=acquired configuration_confirmed=1");
    if (pthread_mutex_init(&p->rx_lock,NULL)) { cp_usb_close(p->usb);free(p);return NULL; }
    p->rx_lock_init=1;
    if (pthread_create(&p->rx_thread,NULL,rx_worker,p)) {
        pthread_mutex_destroy(&p->rx_lock);cp_usb_close(p->usb);free(p);return NULL;
    }
    p->rx_thread_started=1;
    memset(&t,0,sizeof(t));t.context=p;t.write_all=send_usb;t.close_transport=close_usb;t.diagnostic=mux_diagnostic;
    if (mmi_mux_host_init(&p->host,&t)) { close_usb(p);free(p);return NULL; }
    { uint64_t seed=now() ^ (uint64_t)(uintptr_t)p * UINT64_C(0x9e3779b97f4a7c15);
      p->host.next_source_port=(uint16_t)(10000u + (unsigned)((seed>>16)%40000u)); }
    start=p->last=now();
    if (!start || mmi_mux_host_start(&p->host,start,5000)) goto failed;
    while (p->host.state==MMI_MUX_HOST_WAIT_VERSION) if (pump(p,start,5000)) goto failed;
    if (p->host.state!=MMI_MUX_HOST_READY) goto failed;
    p->sequence=(uint32_t)start;return p;
failed:
    fprintf(stderr,"usbmux_version_failed state=%d error=%d\n",(int)p->host.state,p->host.failure);
    if(error && capacity)snprintf(error,capacity,"USBMUX version handshake failed");
    mmi_mux_host_close(&p->host,now());mmi_mux_host_clear(&p->host);close_usb(p);free(p);return NULL;
}
int cp_phone_connect(struct cp_phone *p,uint16_t port,uint32_t timeout,mmi_ld_stream *out)
{
    struct connection *c;uint64_t start;int rc,failure;mmi_mux_connection_state state;
    if (!p || !out || !port || !timeout || timeout>300000 || p->host.state!=MMI_MUX_HOST_READY) return -1;
    c=calloc(1,sizeof(*c));if (!c) return -1;c->phone=p;start=now();
    if (!start || mmi_mux_host_connect(&p->host,port,p->sequence+=65537,start,timeout,&c->handle)) { free(c);return -1; }
    ++p->streams;
    for (;;) {
        rc=mmi_mux_host_connection_status(&p->host,c->handle,&state,&failure);
        if (rc || state==MMI_MUX_CONN_FAILED || state==MMI_MUX_CONN_CLOSED) break;
        if (state==MMI_MUX_CONN_OPEN) {
            memset(out,0,sizeof(*out));out->context=c;out->read=receive_stream;out->write=send_stream;out->now_ms=clock_stream;out->close=close_stream;
            if (port==MMI_MUX_HOST_LOCKDOWN_PORT) {
                out->pair_begin=pair_begin;
                out->pair_sent=pair_sent;
            } else p->service=c->handle;
            return 0;
        }
        if (pump(p,start,timeout)) break;
    }
    close_stream(c);return -1;
}
int cp_phone_carkit_ready(struct cp_phone *p)
{
    return p?mmi_mux_host_enable_live(&p->host,p->service):-1;
}
int cp_phone_close(struct cp_phone *p)
{ if (!p) return 0;if (p->streams) return -1;mmi_mux_host_close(&p->host,now());mmi_mux_host_clear(&p->host);close_usb(p);free(p);return 0; }
