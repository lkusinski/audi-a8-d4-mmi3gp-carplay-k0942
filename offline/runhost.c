#include "cp_h264.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
int rx15_decode_check(void);
int cp_h264_workspace(struct cp_h264 *,unsigned char *,size_t);
static int display(void *ctx,const struct cp_h264_picture *p){
 return fwrite(p->i420,1,(p->width*p->height*3/2),stdout)==(p->width*p->height*3/2)?0:-1;
}
int main(int argc,char **argv){
 static unsigned char c[2048],s[524288],work[576064];unsigned n;
 struct cp_screen_decoder dst;
 struct cp_h264 *d;
 if(argc==1)return rx15_decode_check()!=0;
 d=cp_h264_create(display,NULL);
 assert(d&&cp_h264_workspace(d,work,64)&&!cp_h264_workspace(d,work,sizeof work));
 assert(!cp_h264_screen_decoder(d,&dst));
 while(fread(&n,4,1,stdin)==1){
 int rc;
 if(n&0x80000000u){
 mmi_avc_config info={100,0,30,4,1,1,0};n&=0x7fffffffu;
 assert(n<=sizeof c&&fread(c,1,n,stdin)==n);info.level=c[7];info.compatibility=c[6];info.profile=c[5];
 rc=dst.configure(d,&info,c,n);
 }else{
 assert(n<=sizeof s&&fread(s,1,n,stdin)==n);
 rc=dst.frame(d,s,n,0);
 }
 if(rc){cp_h264_destroy(d);return 52;}
 }
 cp_h264_destroy(d);return 0;
}
