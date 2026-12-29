/* SPDX-License-Identifier: GPL-3.0-only
 * USB recovery helpers for MMI 3G+ (QNX 6.3.2, NXP ISP1561/1562).
 * Concept adapted from wdijahah/bmw-cic-mmi cpl/src/cic/usb_recover_qnx.c
 * (GPL-3.0-only). */
#ifndef MMI_USB_RECOVER_QNX_H
#define MMI_USB_RECOVER_QNX_H

/* Mark that the current USB session hit a bulk timeout/hang. The marker is
 * kept in /dev/shmem so a fresh receiver process can recover before use. */
void mmi_usb_mark_hang(void);

/* Returns 1 if a hang marker was found and USB recovery ran, 0 if no marker,
 * -1 if recovery failed (marker kept). */
int mmi_usb_recover_prepare(void);

/* Individual helpers (also used for diagnostics). */
int mmi_ehci_connected(void);
int mmi_ehci_port_cycle(void);
int mmi_iousb_stop(void);
int mmi_iousb_start(void);

#endif
