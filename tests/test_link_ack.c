/* SPDX-License-Identifier: GPL-3.0-only. In-memory link test, no device or credentials. */
#include "protocol/iap2_link.h"
#include <assert.h>
#include <string.h>
static unsigned char frame[80];
static size_t length;
static int collect(void *ctx,const uint8_t *p,size_t n){
 (void)ctx;assert(n<=sizeof frame);memcpy(frame,p,n);length=n;return 0;
}
static int deliver(void *ctx,uint8_t session,const uint8_t *p,size_t n){
 (void)ctx;(void)session;(void)p;(void)n;return -1;
}
static void check_byte(unsigned char *b,size_t n){
 unsigned sum=0;size_t i;for(i=0;i<n-1;i++)sum+=b[i];b[n-1]=(unsigned char)(0-sum);
}
static void exercise(unsigned retries){
 struct iap2_link *l=iap2_link_create(NULL,collect,deliver);
 unsigned char sync[80],ack[9]={255,90,0,9,64,1,0,0,0};
 unsigned char sample[2]={1,2};unsigned i;
 assert(l&&!iap2_link_start(l,1,1)&&length==23);
 memcpy(sync,frame,length);sync[4]|=64;sync[6]=frame[5];sync[17]=(unsigned char)retries;
 check_byte(sync,9);check_byte(sync+9,length-9);
 assert(!iap2_link_feed(l,sync,23,2)&&iap2_link_state(l)==IAP2_NORMAL);
 assert(!iap2_link_last_data_acked(l));
 for(i=0;i<260;i++){
  assert(!iap2_link_send(l,10,sample,sizeof sample,3+i));
  assert(!iap2_link_last_data_acked(l));
  ack[6]=(uint8_t)(frame[5]-1);check_byte(ack,9);
  assert(!iap2_link_feed(l,ack,9,3+i)&&!iap2_link_last_data_acked(l));
  ack[6]=frame[5];check_byte(ack,9);
  assert(!iap2_link_feed(l,ack,4,3+i)&&!iap2_link_last_data_acked(l));
  assert(!iap2_link_feed(l,ack+4,5,3+i)&&iap2_link_last_data_acked(l));
 }
 iap2_link_destroy(l);
}
int main(void){exercise(0);exercise(4);return 0;}
