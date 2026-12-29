/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_NCM_NOTICE_H
#define MMI_NCM_NOTICE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
struct notice_state {
 unsigned connected,down,up,seen,ignored,partial;
};
static unsigned notice_u32(const unsigned char *p){
 return (unsigned)p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);
}
static int notice_ready(const struct notice_state *s){
 return s->connected && s->down && s->up;
}
static int notice_feed(struct notice_state *s,const unsigned char *p,size_t n){
 unsigned len;
 if(!n || n>16)return -1;
 if(s->partial){
  s->partial=0;
  if(n!=8)return -1;
  s->down=notice_u32(p);s->up=notice_u32(p+4);s->seen++;
  return notice_ready(s);
 }
 while(n){
  if(n<8 || p[0]!=0xa1)return -1;
  len=p[6]+256u*p[7];
  if(p[4]!=3 || p[5]!=0){s->ignored++;return 0;}
  if(p[1]==0){
   if(len || p[2]>1 || p[3])return -1;
   s->connected=p[2];
   if(!s->connected)s->down=s->up=0;
  }else if(p[1]==0x2a){
   if(len!=8 || p[2] || p[3])return -1;
   if(n==8){s->partial=1;return 0;}
   if(n!=16)return -1;
   s->down=notice_u32(p+8);s->up=notice_u32(p+12);
  }else{
   s->ignored++;return 0;
  }
  s->seen++;p+=8+len;n-=8+len;
 }
 return notice_ready(s);
}
#endif
