/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R11_START_CHECK_H
#define R11_START_CHECK_H
#include <stdint.h>
#include <stddef.h>
/* Start only after NCM is pumping. A phone may wait for iAP2 before
 * sending any neighbor traffic, so never wait the full ND budget here. */
static inline int start_link_due(uint64_t now,uint64_t opened,int neighbor)
{
 return opened && now>=opened && (neighbor || now-opened>=1800u);
}
static inline int start_retry_due(uint64_t now,uint64_t ack,unsigned starts,int repeated,int busy)
{
 if(busy || starts!=1 || !ack || now<ack)return 0;
 return now-ack >= (repeated?500u:3000u);
}
#endif
