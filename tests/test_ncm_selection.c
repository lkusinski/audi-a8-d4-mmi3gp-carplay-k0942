/* SPDX-License-Identifier: GPL-3.0-only
 * Synthetic USB descriptors matching the observed function topology.
 * No hardware access, live descriptors or identifiers. */
#include <assert.h>
#include <stdio.h>
#include "phone_link.h"
#include "selection.inc"
#include "ncm_notice.h"
static const unsigned char base[]={
 9,2,0,0,6,6,0,128,50,
 9,4,1,0,2,255,254,2,0,7,5,0x81,2,0,2,0,7,5,1,2,0,2,0,
 9,4,2,0,0,255,253,1,0
};
static const unsigned char first[]={
 9,4,3,0,1,2,13,0,0,5,36,6,3,4,
 13,36,15,1,0,0,0,0,0xea,5,0,0,0,6,36,26,0,1,59,
 7,5,0x87,3,16,0,9,
 9,4,4,0,0,10,0,1,0,9,4,4,1,2,10,0,1,0,
 7,5,0x88,2,0,2,0,7,5,6,2,0,2,0
};
static const unsigned char second[]={
 9,4,5,0,0,2,13,0,0,5,36,6,5,6,
 13,36,15,2,0,0,0,0,0xea,5,0,0,0,6,36,26,0,1,59,
 9,4,6,0,0,10,0,1,0,9,4,6,1,2,10,0,1,0,
 7,5,0x89,2,0,2,0,7,5,7,2,0,2,0
};
static size_t config(unsigned char *b,int reverse,int only_second){
 size_t k=sizeof base;
 memcpy(b,base,k);
 if(!reverse&&!only_second){memcpy(b+k,first,sizeof first);k+=sizeof first;}
 memcpy(b+k,second,sizeof second);k+=sizeof second;
 if(reverse&&!only_second){memcpy(b+k,first,sizeof first);k+=sizeof first;}
 if(only_second)b[4]=4;
 b[2]=(unsigned char)k;b[3]=(unsigned char)(k>>8);return k;
}
int main(void){
 unsigned char bytes[256];
 struct mmi_phone_config cfg;
 struct mmi_ncm_interface net={0},other={0};
 struct mmi_mux_interface mux;
 size_t n;unsigned matches;
 int i;
 for(i=0;i<2;++i){
  n=config(bytes,i,0);
  assert(!mmi_decode_phone_config(bytes,n,&cfg)&&cfg.count==2);
  assert(mmi_phone_configuration(bytes,n,&net,&mux)==1);
  printf("order=%d selected=%u/%u status=%02x in=%02x out=%02x\n",
   i,net.control,net.data,net.notification_in,net.in_endpoint,net.out_endpoint);
  assert(mux.configuration==6&&mux.number==1&&net.usbmux_interface==1);
  assert(pinned_network(&net)&&net.control==3&&net.data==4);
  assert(net.in_endpoint==0x88&&net.out_endpoint==6&&net.mac_string==1&&net.notification_in==0x87);
  assert(net.configuration==6&&net.alternate==1);
  matches=0;cfg.networks[1-i].carplay_label=1;
  consider_config(&cfg,&other,&matches);
  assert(matches==1&&other.control==3&&other.data==4);
  /* Reject a catalog containing only 5/6, even with a CarPlay label. */
  matches=0;mmi_consider_ncm(&cfg.networks[1-i],&other,&matches);assert(matches==0);
  matches=0;mmi_consider_ncm(&net,&other,&matches);
  mmi_consider_ncm(&net,&other,&matches);assert(matches==2);
#define BAD(field,value) do { struct mmi_ncm_interface changed=net;changed.field=value; \
  matches=0;mmi_consider_ncm(&changed,&other,&matches);assert(!matches&&!pinned_network(&changed)); } while(0)
  BAD(configuration,5);BAD(control,5);BAD(data,6);BAD(alternate,0);
  BAD(in_endpoint,0x89);BAD(out_endpoint,7);BAD(usbmux_interface,2);
  BAD(in_packet,64);BAD(out_packet,64);BAD(data_protocol,0);BAD(apple_ethernet,0);
  BAD(mac_string,0);BAD(notification_in,0);BAD(notification_in,0x86);
#undef BAD
  assert(mmi_phone_configuration(bytes,n-1,&net,&mux)<0);
  assert(mmi_ncm_configuration(bytes,n,&net)==1&&net.control==3);
 }
 n=config(bytes,0,1);
 assert(mmi_phone_configuration(bytes,n,&net,&mux)==0&&!net.control&&!net.data);
 bytes[5]=5;assert(mmi_phone_configuration(bytes,n,&net,&mux)==0);
 assert(net.control==0&&net.data==0);
 bytes[5]=6;bytes[sizeof base+13]=5;
 assert(mmi_phone_configuration(bytes,n,&net,&mux)<0);
 {
  struct notice_state st={0};
  unsigned char up[]={0xa1,0,1,0,3,0,0,0};
  unsigned char down[]={0xa1,0,0,0,3,0,0,0};
  unsigned char speed[]={0xa1,42,0,0,3,0,8,0,0,225,245,5,0,225,245,5};
  unsigned char pair[16];
  assert(!notice_feed(&st,down,8));
  assert(!notice_feed(&st,up,8));
  assert(notice_feed(&st,speed,16)==1 && st.down==100000000 && st.up==100000000);
  assert(!notice_feed(&st,down,8) && !st.down && !st.up);
  assert(!notice_feed(&st,speed,8) && st.partial);
  assert(!notice_feed(&st,speed+8,8) && !st.partial);
  up[4]=5;assert(!notice_feed(&st,up,8)&&st.ignored==1);up[4]=3;
  assert(notice_feed(&st,up,8)==1);
  memset(speed+12,0,4);assert(!notice_feed(&st,speed,16));
  memcpy(pair,down,8);memcpy(pair+8,up,8);
  assert(!notice_feed(&st,pair,16)&&st.connected&&!st.down);
  assert(notice_feed(&st,speed,15)<0 && notice_feed(&st,up,7)<0);
  assert(notice_feed(&st,up,0)<0 && notice_feed(&st,speed,17)<0);
  speed[6]=9;assert(notice_feed(&st,speed,16)<0);
  up[0]=0;assert(notice_feed(&st,up,8)<0);
 }
 (void)identity;return 0;
}
