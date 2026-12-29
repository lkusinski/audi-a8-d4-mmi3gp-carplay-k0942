#include "video_route.c"
#include "cp_h264.h"
#include <assert.h>
static int mode,i,opened,stopped,starts;
static struct route *r;
static unsigned char head[HEADER],slot[SLOT],input[524288],work[576064];
uint64_t player_clock(void){return mode==2&&i>4?5000:100+i*100;}
int player_push(struct player *p,const unsigned char *s,size_t n){return mode==3&&i==6?-1:movie_slot(slot,s,n);}
struct player *player_start(const unsigned char *cfg,size_t cn,const unsigned char *s,size_t n){
 assert(++starts==1);assert(!movie_init(head,cfg,cn)&&!movie_slot(slot,s,n));
 return mode==1?NULL:(struct player*)head;
}
int player_status(struct player *p,unsigned *ms,unsigned *slots){
 *ms=mode==2?0:i*100;*slots=i;return (mode==4&&i==12)||(mode==7&&i==39);
}
void player_stop(struct player *p){assert(!opened);stopped++;}
int mmi_vcap_open(void){if(mode==5)return -1;opened=1;return 0;}
int mmi_vcap_close(void){assert(opened);opened=0;return 0;}
int mmi_vcap_owned(void){return mode!=8;}
int mmi_vcap_enable(void){assert(opened);return mode==6?-1:0;}
static int release(void *p){return mode==9?-1:0;}
static int out(void *p,const struct cp_h264_picture *pic){
 route_size(r,pic->width,pic->height);if(route_silent(r))return 0;
 assert(!opened);fwrite(&i,4,1,stdout);assert(fwrite(pic->i420,1,pic->width*pic->height*3/2,stdout)==pic->width*pic->height*3/2);return 0;
}
int main(int argc,char **argv){
 struct cp_h264 *d=cp_h264_create(out,NULL);struct cp_screen_decoder sw,dst;unsigned n;
 mode=atoi(argv[1]);assert(d&&!cp_h264_workspace(d,work,sizeof work)&&!cp_h264_screen_decoder(d,&sw));
 r=route_create(&sw,&dst,NULL,release);assert(r);
 while(fread(&n,4,1,stdin)==1){
 int cfg=n>>31;n&=0x7fffffff;assert(n<=sizeof input&&fread(input,1,n,stdin)==n);
 if(cfg){mmi_avc_config info={100,0,31,4,1,1,0};info.level=input[7];info.compatibility=input[6];info.profile=input[5];
 assert(!dst.configure(r,&info,input,n));}
 else{int rc;++i;if(mode==10&&i==7)r->retained=90;rc=dst.frame(r,input,n,0);
 if(mode==8&&rc){assert(i==5);break;}assert(!rc);
 if((mode==4||mode==7||!mode)&&i==10)assert(route_enabled(r));}
 }
 assert(starts==(mode==11?0:1));assert(mode?(!route_running(r)):route_enabled(r));
 route_free(r);cp_h264_destroy(d);assert(stopped==(mode==1||mode==11?0:1));return 0;
}

