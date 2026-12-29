/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_PROJECTION_H
#define MMI_PROJECTION_H
#include "native/include/cp_plist.h"
#include <string.h>
/* Accept root-relative or absolute RTSP targets, never arbitrary suffixes. */
static inline int projection_route(const char *path,const char *target){
 const char *slash;
 if(!strncmp(path,"rtsp://",7)){
  slash=strchr(path+7,'/');
  if(!slash||slash==path+7)return 0;
  path=slash;
 }
 return !strcmp(path,target);
}
/* Stream connection IDs are opaque 64-bit values. Retain the plist
 * representation of the peer's ID on reply. Never coerce general fields. */
static inline int projection_id(const struct cp_plist *p,int i){
 return p && i>=0 && (unsigned)i<p->count &&
   (p->nodes[i].kind==CP_P_UINT || p->nodes[i].kind==CP_P_SINT);
}
/* Classify notifications without recording their bodies or changing radio state. */
static inline int projection_notice(const struct cp_plist *p){
 int i;size_t n=0;const unsigned char *s;
 if(!p || !p->count || p->nodes[0].kind!=CP_P_DICT)return -1;
 i=cp_plist_find(p,0,"type");
 if(i<0 || p->nodes[i].kind!=CP_P_STRING)return -1;
 s=cp_plist_bytes(p,i,&n);if(!s)return -1;
 if(n==12 && !memcmp(s,"modesChanged",12))return 1;
 if(n==9 && !memcmp(s,"requestUI",9))return 2;
 if(n==16){
  size_t j;
  for(j=0;j<n;j++){
   unsigned ch=s[j];
   if(ch>='A' && ch<='Z')ch+=32;
   if(ch!=(unsigned char)"disablebluetooth"[j])return 0;
  }
  return 3;
 }
 if(n==11 && !memcmp(s,"changeModes",11))return 4;
 if(n==9 && !memcmp(s,"hidReport",9))return 5;
 return 0;
}
static inline int projection_info(struct cp_plist *p,int display){
 int modes,resources,states,areas,view,box,d,id,i,j;
 static const char *const limits[]={"transferPriority","takeConstraint","borrowConstraint","unborrowConstraint"};
 static const unsigned ids[]={2,1,3};
 modes=cp_plist_put(p,0,"modes",CP_P_DICT,NULL,0,0);
 if(modes<0)return -1;
 resources=cp_plist_put(p,modes,"resources",CP_P_ARRAY,NULL,0,0);
 if(resources<0)return -1;
 for(i=1;i<=2;i++){
  d=cp_plist_add(p,resources,CP_P_DICT,NULL,0,0);
  if(d<0 || cp_plist_put(p,d,"resourceID",CP_P_UINT,NULL,0,i)<0 ||
     cp_plist_put(p,d,"transferType",CP_P_UINT,NULL,0,1)<0)return -1;
  for(j=0;j<4;j++)if(cp_plist_put(p,d,limits[j],CP_P_UINT,NULL,0,100)<0)return -1;
 }
 states=cp_plist_put(p,modes,"appStates",CP_P_ARRAY,NULL,0,0);
 if(states<0)return -1;
 for(i=0;i<3;i++){
  d=cp_plist_add(p,states,CP_P_DICT,NULL,0,0);
  if(d<0 || cp_plist_put(p,d,"appStateID",CP_P_UINT,NULL,0,ids[i])<0)return -1;
  if(ids[i]==1){
   id=cp_plist_put(p,d,"speechMode",CP_P_REAL,NULL,0,0);
   if(id<0)return -1;
   p->nodes[id].real=-1.0;
  }else if(cp_plist_put(p,d,"state",CP_P_BOOL,NULL,0,0)<0)return -1;
 }
 areas=cp_plist_put(p,display,"viewAreas",CP_P_ARRAY,NULL,0,0);
 if(areas<0)return -1;
 view=cp_plist_add(p,areas,CP_P_DICT,NULL,0,0);
 if(view<0)return -1;
 for(i=0;i<2;i++){
  box=i?cp_plist_put(p,view,"safeArea",CP_P_DICT,NULL,0,0):view;
  if(box<0 || cp_plist_put(p,box,"widthPixels",CP_P_UINT,NULL,0,800)<0 ||
     cp_plist_put(p,box,"heightPixels",CP_P_UINT,NULL,0,480)<0 ||
     cp_plist_put(p,box,"originXPixels",CP_P_UINT,NULL,0,0)<0 ||
     cp_plist_put(p,box,"originYPixels",CP_P_UINT,NULL,0,0)<0)return -1;
 }
 return cp_plist_put(p,display,"initialViewArea",CP_P_UINT,NULL,0,0)<0?-1:0;
}
#endif
