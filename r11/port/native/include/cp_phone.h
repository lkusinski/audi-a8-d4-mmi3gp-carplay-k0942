/* SPDX-License-Identifier: GPL-3.0-only. Shared USBMUX host -> byte streams. */
#ifndef CP_PHONE_H
#define CP_PHONE_H
#include "cp_usb.h"
#include "protocol/lockdown_channel.h"
struct cp_phone;
struct cp_phone *cp_phone_open(const struct cp_usb_info *,char *,size_t);
int cp_phone_connect(struct cp_phone *,uint16_t port,uint32_t timeout_ms,mmi_ld_stream *);
/* Call immediately after the single CarKit service opens. */
int cp_phone_carkit_ready(struct cp_phone *);
/* Refuses while a returned stream is still alive. Close streams first. */
int cp_phone_close(struct cp_phone *);
#endif
