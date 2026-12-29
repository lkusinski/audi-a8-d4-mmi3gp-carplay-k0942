#define _POSIX_C_SOURCE 200112L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include "cp_rtsp.h"
static int own,opens,closes,ready,nreports,replies,requests;
static unsigned char data[27],sent[64][4];
static int open_test(const char *path,int flags){
 assert(own&&!strcmp(path,"/dev/ipc/ch8")&&flags==(O_RDONLY|O_NONBLOCK));opens++;return 8;
}
static int read_test(int fd,void *b,size_t len){
 assert(own&&fd==8&&len>=27);
 if(!ready){errno=EAGAIN;return -1;}
 ready--;memcpy(b,data,27);return 27;
}
static int close_test(int fd){assert(fd==8);closes++;return 0;}
#define open open_test
#define read read_test
#define close close_test
#include "panel.c"
static int owner(void){return own;}
static int command(void *ctx,const unsigned char *wire,size_t n){
 char msg[700]={0};static struct cp_plist plist;int i;size_t count;
 memcpy(msg,wire,n);char *body=strstr(msg,"\r\n\r\n");assert(body);body+=4;
 assert(!strncmp(msg,"POST /command RTSP/1.0",22));
 assert(atoi(strstr(msg,"Content-Length: ")+16)==n-(body-msg));
 assert(atoi(strstr(msg,"CSeq: ")+6)==nreports+1);
 assert(!cp_plist_parse(&plist,(unsigned char*)body,n-(body-msg)));
 i=cp_plist_find(&plist,0,"type");assert(!memcmp(cp_plist_bytes(&plist,i,&count),"hidSendReport",13)&&count==13);
 i=cp_plist_find(&plist,0,"uuid");assert(!memcmp(cp_plist_bytes(&plist,i,&count),KNOB_UID,8)&&count==8);
 i=cp_plist_find(&plist,0,"hidReport");assert(i>0&&plist.nodes[i].kind==CP_P_DATA);
 memcpy(sent[nreports++],cp_plist_bytes(&plist,i,&count),4);assert(count==4);return 0;
}
static int callback(void *v,const struct cp_rtsp_request *r){
 if(r->response){assert(r->response==200&&r->cseq==1);replies++;}
 else {assert(!strcmp(r->method,"POST"));requests++;}
 return 0;
}
int main(void){
 struct panel p={.fd=-1},q={.fd=-1};static struct cp_plist plist;
 int w;unsigned k;size_t n;
 unsigned char other[27]={1,2,3,1,[12]=17,[15]=128};
 unsigned char rt[]="RTSP/1.0 200 OK\r\nCSeq: 1\r\nContent-Length: 2\r\n\r\nokPOST /command RTSP/1.0\r\nCSeq: 5\r\n\r\n";
 assert(cp_plist_add(&plist,-1,CP_P_DICT,NULL,0,0)==0&&!panel_info(&plist));
 assert(cp_plist_find(&plist,0,"hidDevices")>0);
 assert(!cp_plist_binary(&plist,NULL,0,&n)&&n>100);
 data[14]=1;data[15]=1;data[16]=3;
 panel_step(&p,1,owner,command,NULL);assert(!opens);
 own=1;data[1]=128;ready=3;panel_step(&p,300,owner,command,NULL);
 assert(nreports==1&&sent[0][0]==1);
 data[1]=0;ready=1;panel_step(&p,330,owner,command,NULL);assert(nreports==1);
 data[7]=2;ready=2;panel_step(&p,360,owner,command,NULL);assert(nreports==4&&sent[2][3]==2&&sent[3][3]==2);
 data[7]=0;data[6]=1;ready=1;panel_step(&p,390,owner,command,NULL);assert(sent[4][3]==255);
 data[6]=0;data[1]=64;ready=1;panel_step(&p,420,owner,command,NULL);assert(sent[5][0]==4);
 own=0;panel_step(&p,450,owner,command,NULL);assert(closes==1&&nreports==7&&!sent[6][0]);
 own=1;data[1]=2;ready=1;panel_step(&p,800,owner,command,NULL);assert(sent[7][0]==2);
 panel_step(&p,2030,owner,command,NULL);assert(nreports==9&&!sent[8][0]);
 data[1]=0;data[4]=5;data[0]=255;ready=1;panel_step(&p,2100,owner,command,NULL);assert(nreports==9);
 assert(!panel_parse(&p,other,27,&k,&w)&&panel_parse(&q,other,27,&k,&w)&&k==1&&!w);
 other[0]=2;assert(!panel_parse(&q,other,27,&k,&w));
 for(int i=0;i<27;i++)assert(!panel_parse(&p,data,i,&k,&w));
 data[17]=1;assert(!panel_parse(&p,data,27,&k,&w));data[17]=0;
 data[14]=2;assert(!panel_parse(&p,data,27,&k,&w));data[14]=1;
 for(int i=0;i<256;i++){data[1]=i;assert(panel_parse(&p,data,27,&k,&w)&&k==((!!(i&144))|((i>>4)&4)|(i&2)));}
 data[1]=0;ready=1;panel_step(&p,2150,owner,command,NULL);data[1]=4;ready=3;panel_step(&p,2200,owner,command,NULL);assert(nreports==10&&sent[9][3]==255);
 data[1]=32;ready=3;panel_step(&p,2300,owner,command,NULL);assert(nreports==11&&sent[10][3]==1);
 data[1]=16;ready=3;panel_step(&p,2400,owner,command,NULL);assert(nreports==12&&sent[11][0]==1);
 data[1]=0;ready=1;panel_step(&p,2500,owner,command,NULL);assert(nreports==13&&!sent[12][0]);
 other[0]=1;other[15]=4;assert(panel_parse(&q,other,27,&k,&w)&&w==-1);
 assert(panel_parse(&q,other,27,&k,&w)&&w==0);
 other[15]=32;assert(panel_parse(&q,other,27,&k,&w)&&w==1);
 other[15]=36;assert(panel_parse(&q,other,27,&k,&w)&&!w);
 assert(p.seq==13&&p.short_reads==27);
 panel_close(&p);assert(opens==closes);
 assert(!p.exit_requested);
 memset(data,0,27);data[14]=1;data[15]=1;data[16]=3;
 data[1]=128;ready=1;panel_step(&p,3000,owner,command,NULL);
 data[1]=0;ready=1;panel_step(&p,3030,owner,command,NULL);
 assert(nreports==14&&sent[13][0]==1);
 panel_step(&p,3070,owner,command,NULL);assert(nreports==15&&!sent[14][0]);
 data[0]=2;ready=1;panel_step(&p,3100,owner,NULL,NULL);
 assert(p.exit_requested&&p.fd==-1&&nreports==15);
 q.remote_off=1;other[14]=2;other[15]=0;memcpy(data,other,27);ready=1;
 panel_step(&q,4000,owner,command,NULL);assert(q.exit_requested&&q.fd==-1&&nreports==15);
 assert(closes==opens);
 puts("PASS short select delay, local MEDIA on two layouts without HID");
 struct cp_rtsp *r=cp_rtsp_create(callback,NULL);assert(cp_rtsp_feed(r,rt,sizeof rt-1)<0);cp_rtsp_destroy(r);
 r=cp_rtsp_create(callback,NULL);cp_rtsp_event_replies(r);
 for(int i=0;i<sizeof rt-1;i++)assert(!cp_rtsp_feed(r,rt+i,1));
 assert(requests==1&&replies==1);cp_rtsp_destroy(r);
 puts("PASS 256 masks, 27 truncations, 2 layouts, focus/release, report and response roundtrip");
}
