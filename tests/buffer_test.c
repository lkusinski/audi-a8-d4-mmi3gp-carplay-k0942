#include <assert.h>
#include <stdio.h>
#include "native/src/screen.c"
static unsigned configs,pictures;
static unsigned char raw[524288],wire[524288+144],testkey[32];
static int configure_test(void *v,const mmi_avc_config *c,const unsigned char *a,size_t n){
 assert(n==14&&a[4]==103&&a[12]==104&&c->prefix_bytes==4);
 configs++;return 0;
}
static int frame_test(void *v,const unsigned char *a,size_t n,uint64_t t){
 struct cp_screen *s=*(struct cp_screen **)v;
 assert(a==s->body&&a!=s->plain);
 memset(cp_screen_picture_space(s),0xa5,576064);
 assert(!memcmp(a,"\0\0\0\1",4)&&!memcmp(a+4,raw+4,n-4));
 ++pictures;return 0;
}
static void send_split(struct cp_screen *s,size_t n,unsigned chunk){
 size_t i=0;
 while(i<n){size_t l=n-i<chunk?n-i:chunk;assert(!cp_screen_feed(s,wire+i,l));i+=l;}
}
int main(void){
 struct cp_screen *s;struct cp_screen_decoder d={&s,configure_test,frame_test};
 unsigned char config[]={1,100,0,31,255,225,0,4,103,100,0,31,1,0,2,104,1};
 unsigned sizes[]={8,131072,131073,524288,50};unsigned i;
 s=cp_screen_create(testkey,524288,&d);assert(s&&s->allocated==131088);
 for(i=0;i<5;i++){
  unsigned char nonce[12]={0};crypto_aead_ctx state;
  unsigned n=sizes[i],v=n-4,m=n+16;
  memset(wire,0,128);wire[0]=sizeof config;wire[4]=1;memcpy(wire+128,config,sizeof config);
  send_split(s,128+sizeof config,1);
  memset(wire,0,128);memcpy(wire,&m,4);
  memset(raw,17,n);raw[0]=v>>24;raw[1]=v>>16;raw[2]=v>>8;raw[3]=v;raw[4]=101;
  nonce[4]=i;crypto_aead_init_ietf(&state,testkey,nonce);
  crypto_aead_write(&state,wire+128,wire+128+n,wire,128,raw,n);
  send_split(s,128+m,17+i);
  assert(s->allocated==(i<2?131088:524304)&&pictures==i+1);
 }
 assert(configs==5&&pictures==5&&!cp_screen_eof(s));cp_screen_destroy(s);
 puts("PASS screen buffer boundaries, fragmented records, reuse, reconfigure, cleanup");
}
