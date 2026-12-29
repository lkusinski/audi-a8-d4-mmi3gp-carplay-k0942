/* SPDX-License-Identifier: GPL-3.0-only
 * Single-track constant-size AVC stream. All file offsets fit QNX off_t.
 * Input uses the receiver's four-byte Annex B prefixes exclusively. */
#include "movie.h"
#include <string.h>
typedef unsigned char byte;
static void be(byte *p,unsigned v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static size_t nal(const byte *s,size_t n){
 size_t i;
 if(n<5||memcmp(s,"\0\0\0\1",4))return 0;
 for(i=5;i+4<=n;i++)if(!s[i]&&!s[i+1]&&!s[i+2]&&s[i+3]==1)return i;
 return n;
}
/* High profile: accept only progressive 720x432 or 800x480.
 * Read the SPS prefix from RBSP, with bounded Exp-Golomb fields. */
struct bits {byte data[96];unsigned at,end;int bad;};
static unsigned take(struct bits *b,unsigned n){
 unsigned v=0;
 if(b->at+n>b->end){b->bad=1;return 0;}
 while(n--){v=2*v+((b->data[b->at/8]>>(7-b->at%8))&1);b->at++;}
 return v;
}
static unsigned ue(struct bits *b){
 unsigned k=0;
 while(!take(b,1)){if(b->bad||++k>16){b->bad=1;return 0;}}
 return (1u<<k)-1+take(b,k);
}
static int high_size(const byte *s,size_t n){
 struct bits b;unsigned a,p,i,j=0,z=0,id,poc,k,w,h;
 if(!s||n>2048||(a=nal(s,n))<10||(p=nal(s+a,n-a))<7||a+p!=n||
    s[4]!=0x67||s[5]!=100||(s[7]!=30&&s[7]!=31)||s[a+4]!=0x68)return 0;
 memset(&b,0,sizeof b);
 for(i=8;i<a&&j<sizeof b.data;i++){
  if(z>=2&&s[i]==3){if(i+1>=a||s[i+1]>3)return 0;z=0;continue;}
  b.data[j++]=s[i];z=s[i]?0:z+1;
 }
 b.end=j*8;id=ue(&b);
 if(id>31||ue(&b)!=1||ue(&b)||ue(&b)||take(&b,1)||take(&b,1)||ue(&b)>12)return 0;
 poc=ue(&b);
 if(poc==0){if(ue(&b)>12)return 0;}
 else if(poc==1){
  take(&b,1);ue(&b);ue(&b);k=ue(&b);if(k>255)return 0;
  while(k--)ue(&b);
 }else if(poc!=2)return 0;
 if(ue(&b)>6)return 0;
 take(&b,1);w=ue(&b);h=ue(&b);
 if(!((w==44&&h==26)||(w==49&&h==29))||!take(&b,1))return 0;
 take(&b,1);
 if(take(&b,1)&&(ue(&b)||ue(&b)||ue(&b)||ue(&b)))return 0;
 take(&b,1);if(b.bad)return 0;
 memcpy(b.data,s+a+5,2);b.at=0;b.end=16;
 return ue(&b)<=255&&ue(&b)==id&&!b.bad?(w+1)*16:0;
}
int movie_high(const byte *s,size_t n){return high_size(s,n)!=0;}
int movie_idr(const byte *s,size_t n){
 while(n){size_t z=nal(s,n);if(!z)return 0;if((s[4]&31)==5)return 1;s+=z;n-=z;}return 0;
}
int movie_slot(byte *dst,const byte *s,size_t n){
 size_t a=0;
 if(!n||n>SLOT||(n<SLOT&&SLOT-n<6))return -1;
 while(n){size_t z=nal(s,n);if(!z)return -1;
  be(dst+a,z-4);memcpy(dst+a+4,s+4,z-4);a+=z;s+=z;n-=z;}
 if(a<SLOT){be(dst+a,SLOT-a-4);dst[a+4]=12;memset(dst+a+5,255,SLOT-a-6);dst[SLOT-1]=128;}
 return 0;
}
#define U(v) do{be(b+i,(v));i+=4;}while(0)
#define W(v) do{b[i++]=(v)>>8;b[i++]=(byte)(v);}while(0)
#define D(p,n) do{memcpy(b+i,(p),(n));i+=(n);}while(0)
#define OPEN(t) do{base[depth++]=i;i+=4;D(t,4);}while(0)
#define CLOSE() do{unsigned pos=base[--depth];be(b+pos,i-pos);}while(0)
static const byte matrix[36]={[1]=1,[17]=1,[32]=64};
int movie_init(byte *b,const byte *s,size_t n){
 unsigned width=720,height=432;
 unsigned i=0,base[12],depth=0,a,p;
 if(n>2048||(a=nal(s,n))<8||(p=nal(s+a,n-a))<6||a+p!=n||
    (s[4]&31)!=7||(s[a+4]&31)!=8||(s[5]!=66&&s[5]!=100)||(s[5]==66&&s[7]>30))return -1;
 if(s[5]==100){width=high_size(s,n);if(!width)return -1;if(width==800)height=480;}
 memset(b,0,HEADER);
 OPEN("ftyp");D("isom",4);U(512);D("isomiso2avc1mp41",16);CLOSE();
 OPEN("moov");
 OPEN("mvhd");i+=12;U(7680);U(COUNT*512);U(65536);W(256);i+=10;D(matrix,36);i+=24;U(2);CLOSE();
 OPEN("trak");
 OPEN("tkhd");U(3);i+=8;U(1);U(0);U(COUNT*512);i+=16;D(matrix,36);U(width<<16);U(height<<16);CLOSE();
 OPEN("mdia");
 OPEN("mdhd");i+=12;U(7680);U(COUNT*512);W(0x55c4);W(0);CLOSE();
 OPEN("hdlr");i+=8;D("vide",4);i+=12;D("VideoHandler",13);CLOSE();
 OPEN("minf");OPEN("vmhd");U(1);i+=8;CLOSE();
 OPEN("dinf");OPEN("dref");U(0);U(1);OPEN("url ");U(1);CLOSE();CLOSE();CLOSE();
 OPEN("stbl");OPEN("stsd");U(0);U(1);
 OPEN("avc1");i+=6;W(1);i+=16;W(width);W(height);U(72<<16);U(72<<16);U(0);W(1);i+=32;W(24);W(65535);
 OPEN("avcC");b[i++]=1;D(s+5,3);b[i++]=255;b[i++]=225;W(a-4);D(s+4,a-4);b[i++]=1;W(p-4);D(s+a+4,p-4);if(s[5]==100){D("\xfd\xf8\xf8\0",4);}CLOSE();
 CLOSE();CLOSE();
 OPEN("stts");U(0);U(1);U(COUNT);U(512);CLOSE();
 OPEN("stsc");U(0);U(1);U(1);U(COUNT);U(1);CLOSE();
 OPEN("stsz");U(0);U(SLOT);U(COUNT);CLOSE();
 OPEN("stco");U(0);U(1);U(HEADER);CLOSE();
 CLOSE();CLOSE();CLOSE();CLOSE();CLOSE();
 if(depth||i>HEADER-16)return -1;
 OPEN("free");i=HEADER-8;CLOSE();U(SLOT*COUNT+8);D("mdat",4);return 0;
}
