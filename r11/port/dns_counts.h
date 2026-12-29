/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R11_DNS_COUNTS_H
#define R11_DNS_COUNTS_H
#include <stddef.h>
#include <string.h>
struct dns_counts { unsigned queries,responses,airplay,carplay,other,invalid,empty,limited; };
/* Match the final three labels only. Follow bounded backward pointers.
 * Do not retain host or service-instance names. */
static int dns_question(const unsigned char *msg,unsigned len,unsigned *offset)
{
 unsigned pos=*offset,resume=0,steps=0,total=1,last=0,prev=0,service=0;
 while(pos<len && ++steps<=48){
  unsigned n=msg[pos++],i,tag=0;
  if(!n){
   unsigned end=resume?resume:pos;
   if(end+4>len)return -1;
   *offset=end+4;
   return last==4 && prev==3 ? service:0;
  }
  if((n&192)==192){
   unsigned target;
   if(pos>=len)return -1;
   target=((n&63)<<8)|msg[pos];
   if(target<12 || target>=pos-1)return -1;
   if(!resume)resume=pos+1;
   pos=target;
   continue;
  }
  if(n>63 || pos+n>len || (total+=n+1)>255)return -1;
  if(n==8 || n==4 || n==5){
   char label[8];
   for(i=0;i<n;i++){
    unsigned c=msg[pos+i];
    label[i]=(char)(c>='A' && c<='Z'?c+32:c);
   }
   if(n==8 && !memcmp(label,"_airplay",8))tag=1;
   if(n==8 && !memcmp(label,"_carplay",8))tag=2;
   if(n==4 && !memcmp(label,"_tcp",4))tag=3;
   if(n==5 && !memcmp(label,"local",5))tag=4;
  }
  service=prev;prev=last;last=tag;pos+=n;
 }
 return -1;
}
static void dns_count(struct dns_counts *d,const unsigned char *udp,size_t n)
{
 unsigned len,count,i,offset=12;
 if(n<20)return;
 len=udp[4]*256u+udp[5];
 if(len<20 || len>n)return;
 if(udp[10]&128){d->responses++;return;}
 d->queries++;
 count=udp[12]*256u+udp[13];
 if(!count)d->empty++;
 if(count>16){count=16;d->limited++;}
 for(i=0;i<count;i++){
  int t=dns_question(udp+8,len-8,&offset);
  if(t<0){d->invalid++;break;}
  if(t==1)d->airplay++;
  else if(t==2)d->carplay++;
  else d->other++;
 }
}
#endif
