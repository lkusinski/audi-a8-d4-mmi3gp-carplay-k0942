/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "projection.h"
struct mmi_live_service {char device_id[18];};
#include "projection.inc"
static struct cp_plist p,q;
static unsigned char wire[65536];
static int find(int d,const char *k){
 int i=cp_plist_find(&q,d,k);
 assert(i>=0);return i;
}
static int first(int d,const char *k){
 int i=find(d,k);assert(q.nodes[i].kind==CP_P_ARRAY && q.nodes[i].child>=0);
 return q.nodes[i].child;
}
int main(int argc,char **argv){
 size_t n;int modes,d,r,v,st;
 struct mmi_live_service service={"02:00:00:00:00:01"};
 cp_plist_init(&p);
 assert(!info(&service,&p));
 assert(!cp_plist_binary(&p,wire,sizeof wire,&n));
 assert(!cp_plist_parse(&q,wire,n));
 d=first(0,"displays");v=first(d,"viewAreas");
 assert(q.nodes[find(d,"features")].integer==2);
 assert(q.nodes[find(d,"primaryInputDevice")].integer==3);
 {int knob=first(0,"hidDevices");size_t z,other;
  int a=find(d,"uuid"),b=find(knob,"displayUUID");
  assert(q.nodes[b].length==36&&q.nodes[a].length==36);
  assert(!memcmp(cp_plist_bytes(&q,a,&z),cp_plist_bytes(&q,b,&other),36));
  assert(q.nodes[find(knob,"hidDescriptor")].kind==CP_P_DATA);
 }
 assert(q.nodes[find(d,"widthPixels")].integer==800 && q.nodes[find(v,"heightPixels")].integer==480);
 assert(q.nodes[find(find(v,"safeArea"),"widthPixels")].integer==800);
 modes=find(0,"modes");r=first(modes,"resources");
 assert(q.nodes[find(r,"resourceID")].integer==1);
 assert(q.nodes[find(r,"takeConstraint")].integer==100);
 r=q.nodes[r].next;assert(q.nodes[find(r,"resourceID")].integer==2);
 st=first(modes,"appStates");st=q.nodes[st].next;
 assert(q.nodes[find(st,"speechMode")].real==-1.0);
 assert(first(0,"audioFormats")>=0 && first(0,"audioLatencies")>=0);
 printf("projection nodes=%u bytes=%lu\n",p.count,(unsigned long)n);
 if(argc==2){FILE *f=fopen(argv[1],"wb");assert(f);assert(fwrite(wire,1,n,f)==n);assert(!fclose(f));}
 assert(projection_route("/command","/command"));
 assert(projection_route("rtsp://[fe80::1]:7000/info","/info"));
 assert(!projection_route("rtsp://host/other/info","/info"));
 assert(!projection_route("/other/info","/info"));
 assert(!projection_route("rtsp:///command","/command"));
 assert(projection_notice(&q)<0);
 cp_plist_init(&p);assert(cp_plist_add(&p,-1,CP_P_DICT,NULL,0,0)==0);
 assert(cp_plist_put(&p,0,"type",CP_P_STRING,"modesChanged",12,0)>0);
 assert(projection_notice(&p)==1);
 cp_plist_init(&p);assert(cp_plist_add(&p,-1,CP_P_DICT,NULL,0,0)==0);
 assert(cp_plist_put(&p,0,"type",CP_P_STRING,"requestUI",9,0)>0);
 assert(projection_notice(&p)==2);
 p.bytes[p.used-1]='X';assert(projection_notice(&p)==0);
 {
  int j,k;const char *names[]={"disableBluetooth","DisableBluetooth","changeModes","hidReport","unsupported"};
  const int kinds[]={3,3,4,5,0};
  for(j=0;j<5;j++){
   cp_plist_init(&p);assert(cp_plist_add(&p,-1,CP_P_DICT,NULL,0,0)==0);
   assert(cp_plist_put(&p,0,"type",CP_P_STRING,names[j],strlen(names[j]),0)>0);
   assert(projection_notice(&p)==kinds[j]);
  }
  for(j=0;j<3;j++){
   uint64_t bits=j?UINT64_C(0x8000000000000001):7;
   enum cp_plist_kind kind=j==1?CP_P_SINT:CP_P_UINT;
   cp_plist_init(&p);assert(cp_plist_add(&p,-1,CP_P_DICT,NULL,0,0)==0);
   k=cp_plist_put(&p,0,"streamConnectionID",kind,NULL,0,bits);
   assert(projection_id(&p,k)&&!projection_id(&p,k-1)&&!projection_id(&p,-2));
   assert(!cp_plist_binary(&p,wire,sizeof wire,&n)&&!cp_plist_parse(&q,wire,n));
   k=find(0,"streamConnectionID");
   assert(projection_id(&q,k)&&q.nodes[k].kind==kind&&q.nodes[k].integer==bits);
  }
 }
 p.count=CP_PLIST_NODES;assert(projection_info(&p,0)<0);
 return 0;
}
