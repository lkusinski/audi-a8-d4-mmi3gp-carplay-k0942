#include "cp_lockdown.h"
#include <string.h>
#include <stdlib.h>
static uint64_t t;
static unsigned scenario,badtime;static unsigned mode,reads,writes,sent,elapsed,step;
static struct cp_plist req,res;
static unsigned char mem[400000];
static unsigned used;
void *malloc(size_t n){unsigned off=used;used+=(n+15)&~15;return mem+off;}
void free(void *p){}
void *memcpy(void *d,const void *s,size_t n){char *x=d;const char*y=s;while(n--)*x++=*y++;return d;}
void *memset(void *d,int a,size_t n){char*x=d;while(n--)*x++=a;return d;}
size_t strlen(const char*s){size_t n=0;while(s[n])n++;return n;}
int memcmp(const void*a,const void*b,size_t n){const char*x=a,*y=b;while(n--){if(*x++!=*y++)return 1;}return 0;}
int cp_plist_find(const struct cp_plist*p,int i,const char*k){return *k=='R'&&k[2]=='q'?1:-1;}
const unsigned char *cp_plist_bytes(const struct cp_plist*p,int i,size_t*n){*n=mode?4:8;return (const unsigned char*)(mode?"Pair":"SetValue");}
int cp_plist_parse(struct cp_plist*p,const unsigned char*b,size_t n){return n!=1;}
int cp_plist_xml(const struct cp_plist*p,unsigned char*b,size_t n,size_t*len){*len=mode?4474:320;return 0;}
static uint64_t clock_cb(void*v){return t;}
static ptrdiff_t wr(void*v,const uint8_t*b,size_t n,uint32_t ms){writes++;if(scenario==1)t--;else t+=step;
if(scenario==2)return -2;if(scenario==3)return -1;return n;}
static ptrdiff_t rd(void*v,uint8_t*b,size_t n,uint32_t ms){if(ms!=(mode?45000:5000)-step-(reads?elapsed:0))badtime=1;
if(scenario==4)return -2;if(scenario==5)return -1;if(scenario==6)return 0;
if(!reads++){t+=elapsed;memset(b,0,n);b[3]=1;}return n;}
static int begin(void*v,uint64_t limit){if(scenario==9){t+=45000;return 0;}return limit==t+45000?0:-2;}
static int done(void*v,uint32_t remaining){sent++;if(scenario==7)t--;if(scenario==8)t+=remaining;return remaining==45000-step?0:-2;}
static void end(void*v){}
static int run(uint64_t start,unsigned pair,unsigned wait,unsigned cost){
 mmi_ld_channel c; mmi_ld_stream stream={0,rd,wr,clock_cb,end,done,begin};
 mode=pair;t=start;reads=writes=sent=used=0;elapsed=wait;step=cost;
 res.nodes[0].kind=CP_P_DICT;res.nodes[1].kind=req.nodes[1].kind=CP_P_STRING;
 mmi_ld_init(&c,&stream,131072);
 return cp_ld_request(&c,&req,&res,mode?45000:5000);
}
static void output(unsigned char *b,unsigned n){
 register int nr __asm__("r3")=4;register int fd __asm__("r4")=1;
 register void *buf __asm__("r5")=b;register int len __asm__("r6")=n;
 __asm__ volatile("trapa #0x11"::"r"(nr),"r"(fd),"r"(buf),"r"(len):"memory");
}
int main(void){
 unsigned i,j,k;unsigned char data[6];
 for(i=0;i<128;i++)for(j=0;j<2;j++)for(k=0;k<11;k++){
 uint64_t start=(((uint64_t)i)<<32)+0xfffffff0U-i;
 unsigned cost=i*17;
 scenario=k;badtime=0;
 if(k==10)start=UINT64_MAX-100;
 int r=run(start,j,i*13,cost);
 data[0]=i;data[1]=j;data[2]=k;data[3]=-r;data[4]=writes;data[5]=badtime;output(data,6);
 }
 return 0;
}
void _start(void){int r=main();register int nr __asm__("r3")=1;register int status __asm__("r4")=r;__asm__ volatile("trapa #0x11"::"r"(nr),"r"(status):"memory");for(;;){}}

