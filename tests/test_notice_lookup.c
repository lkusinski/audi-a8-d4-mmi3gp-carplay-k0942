/* SPDX-License-Identifier: GPL-3.0-only */
#include <errno.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char _uint8;
struct usbd_device {int unused;};
struct usbd_desc_node {int unused;};
struct usbd_pipe {int unused;};
typedef struct {unsigned idVendor,idProduct;} usbd_device_descriptor_t;
typedef struct {unsigned bLength,bDescriptorType,bInterfaceNumber,bAlternateSetting,bNumEndpoints,bInterfaceClass,bInterfaceSubClass;} usbd_interface_descriptor_t;
typedef struct {unsigned bLength,bDescriptorType,bEndpointAddress,bmAttributes,wMaxPacketSize,bInterval;} usbd_endpoint_descriptor_t;
typedef union {
 usbd_interface_descriptor_t interface;
 usbd_endpoint_descriptor_t endpoint;
 struct {unsigned bConfigurationValue;} configuration;
} usbd_descriptors_t;
struct notice_pipe {
 struct usbd_device *device;
 struct usbd_pipe *pipe;
 struct {struct {unsigned vendor,device;} ident;} instance;
};
struct api {
 usbd_device_descriptor_t *(*device)(struct usbd_device *,struct usbd_desc_node **);
 usbd_descriptors_t *(*parse)(struct usbd_device *,struct usbd_desc_node *,_uint8,int,struct usbd_desc_node **);
 int (*open_pipe)(struct usbd_device *,usbd_descriptors_t *,struct usbd_pipe **);
};
struct context {struct api a;void *library;};
struct bulk {struct notice_pipe notice;struct context *c;};
static int mode,opens;
static struct usbd_desc_node root,cfg,in,en;
static struct usbd_pipe pipe_obj;
static usbd_device_descriptor_t dev;
static usbd_descriptors_t iface,endpoint,other,conf;
static usbd_device_descriptor_t *device(struct usbd_device *d,struct usbd_desc_node **node){
 *node=(mode==1||mode==15)?NULL:&root;
 return (mode==2||mode==14)?NULL:&dev;
}
static usbd_interface_descriptor_t *direct(struct usbd_device *d,_uint8 c,_uint8 i,_uint8 a,struct usbd_desc_node **node){
 assert(c==6 && i==3 && a==0);
 if(mode==4||mode==15)return NULL;
 *node=mode==5?NULL:&in;
 return &iface.interface;
}
static usbd_endpoint_descriptor_t *direct_ep(struct usbd_device *d,_uint8 c,_uint8 i,_uint8 a,_uint8 e,struct usbd_desc_node **node){
 assert(c==6 && i==3 && a==0 && e==0x87);
 *node=&en;return &endpoint.endpoint;
}
static void *lookup(void *lib,const char *name){
 if(mode==3||mode==16||mode==17)return NULL;
 if(!strcmp(name,"usbd_interface_descriptor"))return direct;
 assert(!strcmp(name,"usbd_endpoint_descriptor"));
 return mode==7?NULL:direct_ep;
}
#define dlsym lookup
static usbd_descriptors_t *parse(struct usbd_device *d,struct usbd_desc_node *node,_uint8 t,int i,struct usbd_desc_node **result){
 assert(result);
 if(node==&root){assert(t==2);*result=&cfg;return i||mode==16?NULL:&conf;}
 if(node==&cfg){assert(t==4);*result=&in;return i||mode==17?NULL:&iface;}
 assert(node==&in && t==5);
 *result=&en;
 if(mode==7||mode==18)return NULL;
 if(mode==6 && !i)return &other;
 return i==(mode==6)?&endpoint:NULL;
}
static int open_pipe(struct usbd_device *d,usbd_descriptors_t *e,struct usbd_pipe **p){
 assert(e==&endpoint && ++opens==1);
 if(mode==11){errno=EBUSY;return -1;}
 if(mode!=12)*p=&pipe_obj;
 return 0;
}
static int detached(struct bulk *b){return mode==13;}
#include "notice_lookup.inc"
int main(void){
 struct context c={{device,parse,open_pipe},NULL};
 for(mode=0;mode<22;mode++){
  struct bulk b={0};
  int ok=mode<=6 || mode==18;
  b.c=&c;opens=0;
  b.notice.instance.ident.vendor=0x05ac;
  b.notice.instance.ident.device=mode==14?0:0x12a8;
  dev=(usbd_device_descriptor_t){0x05ac,0x12a8};
  conf.configuration.bConfigurationValue=6;
  iface.interface=(usbd_interface_descriptor_t){9,4,3,0,1,2,13};
  endpoint.endpoint=(usbd_endpoint_descriptor_t){7,5,0x87,3,16,11};
  other.endpoint.bEndpointAddress=0x88;
  if(mode==8)iface.interface.bInterfaceNumber=5;
  if(mode==9)endpoint.endpoint.bmAttributes=2;
  if(mode==10)endpoint.endpoint.wMaxPacketSize=64;
  if(mode==19)endpoint.endpoint.bEndpointAddress=7;
  if(mode==20)dev.idProduct=1;
  if(mode==21)endpoint.endpoint.bInterval=0;
  assert((notice_endpoint(&b)==0)==ok);
  assert(opens==(ok||mode==11||mode==12));
  assert((b.notice.pipe!=NULL)==ok);
 }
 puts("22 endpoint cases passed");return 0;
}
