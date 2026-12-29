/* SPDX-License-Identifier: GPL-3.0-only */
#include "video_route.h"
#include "oem_player.h"
#include "movie.h"
#include <assert.h>
#include <string.h>
struct player {int active;};
static struct player fake;
static unsigned char hdr[HEADER],slot[SLOT];
static unsigned now=10,layer,sw,read_slots;
uint64_t player_clock(void){return now;}
struct player *player_start(const unsigned char *c,size_t n,const unsigned char *s,size_t z){
 assert(!movie_init(hdr,c,n)&&!movie_slot(slot,s,z));
 fake.active=1;return &fake;
}
int player_push(struct player *p,const unsigned char *s,size_t n){assert(p->active);return movie_slot(slot,s,n);}
int player_status(struct player *p,unsigned *ms,unsigned *slots){assert(p->active);*ms=300;*slots=read_slots;return 0;}
void player_stop(struct player *p){p->active=0;}
int mmi_vcap_open(void){layer=1;return 0;}
int mmi_vcap_enable(void){assert(layer==1);layer=2;return 0;}
int mmi_vcap_close(void){layer=0;return 0;}
int mmi_vcap_owned(void){return layer>0;}
static int release(void *v){return 0;}
static int config(void *v,const mmi_avc_config *c,const unsigned char *s,size_t n){sw++;return 0;}
static int frame(void *v,const unsigned char *s,size_t n,uint64_t t){sw++;return 0;}
int main(void){
 unsigned char c[]={0,0,0,1,103,100,0,30,172,180,5,161,188,128,0,0,0,1,104,206,60,128};
 unsigned char pic[]={0,0,0,1,65,128};
 mmi_avc_config info={100,0,30,4,1,1,0};
 struct cp_screen_decoder soft={0,config,frame},dst;
 struct route *r=route_create(&soft,&dst,0,release);
 unsigned i;
 assert(r);
 for(i=0;i<sizeof c-1;i++)assert(!movie_high(c,i));
 c[11]^=32;assert(!movie_high(c,sizeof c));c[11]^=32;
 c[7]=info.level=31;
 assert(!dst.configure(r,&info,c,sizeof c)&&sw==1);
 pic[4]=101;assert(!dst.frame(r,pic,sizeof pic,0)&&sw==2&&!fake.active);
 c[7]=info.level=30;
 assert(!dst.configure(r,&info,c,sizeof c)&&sw==3);
 assert(!dst.frame(r,pic,sizeof pic,0)&&sw==4&&!fake.active);
 info.profile=c[5]=66;
 assert(!dst.configure(r,&info,c,sizeof c)&&sw==5);
 assert(!dst.frame(r,pic,sizeof pic,0)&&sw==6);
 route_free(r);return 0;
}
