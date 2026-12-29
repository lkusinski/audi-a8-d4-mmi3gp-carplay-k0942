#define _QNX_SOURCE 1
#define _POSIX_C_SOURCE 200112L
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "panel.h"
/* SPDX-License-Identifier: GPL-3.0-only
 * MMI3G-Toolkit #19 comments 7105196180, 7105589337, 7107070426.
 * Foreground navigation only. No raw panel data is retained or logged. */
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
int panel_info(struct cp_plist *p){
 /* Generic Desktop multi-axis controller. Select, AC Home, AC Back,
    five constant bits, absolute X/Y, relative wheel. */
 static const unsigned char desc[]={
  5,1,9,8,161,1,21,0,37,1,117,1,149,1,5,9,9,1,129,2,
  5,12,10,35,2,10,36,2,149,2,129,2,149,5,129,3,
  5,1,9,1,161,0,21,129,37,127,117,8,149,2,9,48,9,49,129,2,192,
  149,1,9,56,129,6,192};
 int a=cp_plist_put(p,0,"hidDevices",CP_P_ARRAY,NULL,0,0);
 int d=a<0?-1:cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
 if(d<0||cp_plist_put(p,d,"uuid",CP_P_STRING,KNOB_UID,sizeof KNOB_UID-1,0)<0||
 cp_plist_put(p,d,"name",CP_P_STRING,"MMI Rotary",10,0)<0||
 cp_plist_put(p,d,"displayUUID",CP_P_STRING,SCREEN_UID,sizeof SCREEN_UID-1,0)<0||
 cp_plist_put(p,d,"hidCountryCode",CP_P_UINT,NULL,0,0)<0||
 cp_plist_put(p,d,"hidProductID",CP_P_UINT,NULL,0,1)<0||
 cp_plist_put(p,d,"hidVendorID",CP_P_UINT,NULL,0,2)<0||
 cp_plist_put(p,d,"hidDescriptor",CP_P_DATA,desc,sizeof desc,0)<0)return -1;
 return 0;
}
static int panel_command(unsigned seq,const unsigned char report[4],unsigned char *wire,size_t cap){
 struct cp_plist *p=calloc(1,sizeof *p);unsigned char body[384];size_t len;int h;
 if(!p)return -1;
 if(cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)!=0||
 cp_plist_put(p,0,"type",CP_P_STRING,"hidSendReport",13,0)<0||
 cp_plist_put(p,0,"uuid",CP_P_STRING,KNOB_UID,sizeof KNOB_UID-1,0)<0||
 cp_plist_put(p,0,"hidReport",CP_P_DATA,report,4,0)<0||
 cp_plist_binary(p,body,sizeof body,&len)){free(p);return -1;}
 free(p);
 h=snprintf((char *)wire,cap,"POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: %u\r\nCSeq: %u\r\n\r\n",(unsigned)len,seq);
 if(h<1||(size_t)h+len>cap)return -1;
 memcpy(wire+h,body,len);return h+(int)len;
}
static int panel_parse(struct panel *p,const unsigned char *b,int n,unsigned *buttons,int *wheel){
 int layout;unsigned mask,menu;
 static const unsigned char prefix[]={2,3,1,0,0,0,0,0,0,0,0,17};
 if(n!=27){p->short_reads++;return 0;}
 *wheel=0;
 if(b[0]>=1&&b[0]<=3&&!memcmp(b+1,prefix,sizeof prefix)){
  if(b[0]!=1||b[13])return 0;
  layout=2;menu=b[14];mask=b[15];
 }else{
  if(b[14]!=1||b[15]!=1||b[16]!=3||b[17]!=0||b[6]>127||b[7]>127||(b[6]&&b[7]))return 0;
  layout=1;menu=b[0];mask=b[1];*wheel=(int)b[7]-(int)b[6];
 }
 if(p->layout&&p->layout!=layout)return 0;
 p->layout=layout;
 if(menu==2){p->exit_requested=1;*buttons=0;*wheel=0;return 1;}
 /* Lower soft keys provide one focus step per press, even on panels
    with an unknown rotary format. Never repeat a held soft key. */
 if(!*wheel&&(mask&36)!=36){
  if(mask&~p->soft&4)*wheel=-1;
  if(mask&~p->soft&32)*wheel=1;
 }
 p->soft=mask&36;
 *buttons=((mask&144)?CP_K_SELECT:0)|((mask&64)?CP_K_BACK:0)|((mask&2)?CP_K_HOME:0);
 return 1;
}

static int panel_emit(struct panel *p,unsigned buttons,int wheel,panel_tx tx,void *ctx){
 unsigned char report[4],wire[640];int n;
 if(!tx||p->remote_off)return 0;
 if(!wheel&&buttons==p->knob.buttons)return 0;
 if((buttons&1)&&!(p->knob.buttons&1))p->clicks++;
 if((buttons&2)&&!(p->knob.buttons&2))p->homes++;
 if((buttons&4)&&!(p->knob.buttons&4))p->backs++;
 if(wheel)p->steps++;
 if(cp_knob_report(&p->knob,p->knob.generation,buttons,wheel,report))return -1;
 n=panel_command(p->seq+1,report,wire,sizeof wire);
 if(n<0||tx(ctx,wire,(size_t)n)){p->txfail++;return -1;}
 p->seq++;
 return 0;
}
void panel_close(struct panel *p){
 unsigned char zero[4];
 if(p->fd>=0)close(p->fd);
 p->fd=-1;
 if(p->knob.active)cp_knob_end(&p->knob,zero);
 p->held=0;p->soft=0;p->release_at=0;
}
void panel_step(struct panel *p,uint64_t now,int (*owner)(void),panel_tx tx,void *ctx){
 unsigned i,keys;int wheel,n;unsigned char b[28];
 if(p->disabled||p->exit_requested||now<p->due)return;
 p->due=now+25;
 if(!owner()){
  if(p->knob.active&&panel_emit(p,0,0,tx,ctx))p->disabled=1;
  panel_close(p);p->due=now+250;return;
 }
 if(p->fd<0){
  p->fd=open("/dev/ipc/ch8",O_RDONLY|O_NONBLOCK);
  if(p->fd<0&&(errno==EAGAIN||errno==EINTR||errno==EBUSY)){p->due=now+500;return;}
  if(p->fd<0){fprintf(stderr,"panel_unavailable=%d\n",errno);p->disabled=1;return;}
  if(cp_knob_begin(&p->knob,1))goto stop;
  puts("panel=foreground");
 }
 /* A full press and release can arrive in one read cycle. Keep Select
    visible across service ticks without sleeping in the video loop. */
 if(p->release_at&&p->held==0&&now>=p->release_at){
  p->release_at=0;
  if(panel_emit(p,0,0,tx,ctx))p->remote_off=1;
 }
 for(i=0;i<8;i++){
  n=read(p->fd,b,sizeof b);
  if(n<0&&(errno==EAGAIN||errno==EINTR||errno==EWOULDBLOCK))break;
  if(!n)break;
  if(n<0)goto stop;
  if(!panel_parse(p,b,n,&keys,&wheel)){p->ignored++;if(n==27)p->unknown++;continue;}
  if(!p->accepted++)fprintf(stderr,"panel_layout=%d\n",p->layout);
  if(p->exit_requested){
   panel_close(p);puts("panel_exit=media");return;
  }
  if(!tx||p->remote_off)continue;
  if(!keys&&!wheel&&p->knob.buttons==CP_K_SELECT&&p->release_at>now){p->held=0;continue;}
  if(p->release_at&&(keys!=CP_K_SELECT||wheel||!p->held)){
   p->release_at=0;
   if(panel_emit(p,0,0,tx,ctx)){p->remote_off=1;continue;}
  }
  if(keys==CP_K_SELECT&&p->knob.buttons!=CP_K_SELECT)p->release_at=now+70;
  if(panel_emit(p,keys,wheel,tx,ctx)){p->remote_off=1;continue;}
  p->held=keys?now+1200:0;
 }
 if(p->held&&now>=p->held){if(panel_emit(p,0,0,tx,ctx))p->remote_off=1;p->held=0;p->release_at=0;}
 return;
stop:
 if(p->knob.active&&p->knob.buttons)panel_emit(p,0,0,tx,ctx);
 panel_close(p);p->disabled=1;puts("panel=stopped");
}
