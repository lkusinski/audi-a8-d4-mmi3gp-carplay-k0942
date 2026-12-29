/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "ih264_typedefs.h"
#include "iv.h"
#include "ivd.h"
#include "ih264d.h"
#include "cp_h264.h"
/* Header validation selects exactly one layout. The existing 720 test
 * and phone fallback keep the original memory budget. */
#define LIMIT (d->width==800?8448u*1024u:6912u*1024u)
struct cp_h264{
 iv_obj_t *h;
 cp_h264_output out;
 void *ctx;
 unsigned width,height,capacity;unsigned used,peak,frames,configured,failed;
 unsigned char *image,*in;
};
static void *getmem(void *v,WORD32 a,WORD32 size){
 struct cp_h264 *d=v;uintptr_t *p;void *raw;unsigned total;
 if(size<=0||a<0||a>4096||(a&(a-1)))return NULL;
 if(a<(int)sizeof(uintptr_t))a=sizeof(uintptr_t);
 total=(unsigned)size+a+2*sizeof(uintptr_t);
 if(total>LIMIT-d->used){fprintf(stderr,"memory limit used=%u request=%u\n",d->used,total);return NULL;}
 raw=calloc(1,total);
 if(!raw){fprintf(stderr,"decoder_alloc_failed used=%u request=%u\n",d->used,total);return NULL;}
 p=(uintptr_t*)(((uintptr_t)raw+2*sizeof(uintptr_t)+a-1)&~(uintptr_t)(a-1));
 p[-1]=(uintptr_t)raw;p[-2]=total;d->used+=total;if(d->used>d->peak)d->peak=d->used;
 return p;
}
static void dropmem(void *v,void *ptr){
 struct cp_h264 *d=v;uintptr_t *p=ptr;if(p){d->used-=p[-2];free((void*)p[-1]);}
}
static void end(struct cp_h264 *d){
 ih264d_delete_ip_t i;memset(&i,0,sizeof i);ih264d_delete_op_t o;memset(&o,0,sizeof o);
 if(!d->h)return;
 i.s_ivd_delete_ip_t.u4_size=sizeof i;i.s_ivd_delete_ip_t.e_cmd=IVD_CMD_DELETE;
 o.s_ivd_delete_op_t.u4_size=sizeof o;
 ih264d_api_function(d->h,&i,&o);d->h=NULL;
 fprintf(stderr,"decoder_frames=%u peak=%u remaining=%u\n",d->frames,d->peak,d->used);
}
struct cp_h264 *cp_h264_create(cp_h264_output out,void *ctx){
 struct cp_h264 *d=calloc(1,sizeof(*d));if(!d)return NULL;
 d->out=out;d->ctx=ctx;d->in=getmem(d,64,131072+128);
 if(!d->in){cp_h264_destroy(d);return NULL;}
 return d;
}
void cp_h264_destroy(struct cp_h264 *d){if(d){dropmem(d,d->in);end(d);free(d);}}
/* Borrow the idle unpack buffer only after conversion to separate Annex B. */
int cp_h264_workspace(struct cp_h264 *d,unsigned char *b,size_t size){
 uintptr_t skip=(-(uintptr_t)b)&63u;
 if(!d||!b||size<466560+skip||d->h)return -1;
 d->capacity=size-skip;d->image=b+skip;return 0;
}
static int mode(struct cp_h264 *d,int header){
 ivd_ctl_set_config_ip_t i;memset(&i,0,sizeof i);ivd_ctl_set_config_op_t o;memset(&o,0,sizeof o);
 i.u4_size=sizeof i;i.e_cmd=IVD_CMD_VIDEO_CTL;i.e_sub_cmd=IVD_CMD_CTL_SETPARAMS;
 i.e_vid_dec_mode=header?IVD_DECODE_HEADER:IVD_DECODE_FRAME;
 i.e_frm_skip_mode=IVD_SKIP_NONE;i.e_frm_out_mode=IVD_DECODE_FRAME_OUT;o.u4_size=sizeof o;
 return ih264d_api_function(d->h,&i,&o);
}
static int decode(struct cp_h264 *d,const unsigned char *s,size_t n,int header){
 ih264d_video_decode_ip_t ip;memset(&ip,0,sizeof ip);ih264d_video_decode_op_t op;memset(&op,0,sizeof op);
 ivd_video_decode_ip_t *i=&ip.s_ivd_video_decode_ip_t;
 ivd_video_decode_op_t *o=&op.s_ivd_video_decode_op_t;
 struct cp_h264_picture pic;memset(&pic,0,sizeof pic);
 int rc;
 if(!s||!n||n>131072||!d->h||d->failed){fprintf(stderr,"decoder_input_rejected bytes=%u\n",(unsigned)n);return -1;}
 memcpy(d->in,s,n);memset(d->in+n,0,128);
 i->u4_size=sizeof ip;o->u4_size=sizeof op;i->e_cmd=IVD_CMD_VIDEO_DECODE;
 i->u4_num_Bytes=n;i->pv_stream_buffer=d->in;i->u4_ts=d->frames;
 unsigned pixels=header?720*432:d->width*d->height;
 if(!pixels||pixels*3/2>d->capacity)return -1;
 i->s_out_buffer.u4_num_bufs=3;
 i->s_out_buffer.pu1_bufs[0]=d->image;i->s_out_buffer.pu1_bufs[1]=d->image+pixels;i->s_out_buffer.pu1_bufs[2]=d->image+pixels*5/4;
 i->s_out_buffer.u4_min_out_buf_size[0]=pixels;
 i->s_out_buffer.u4_min_out_buf_size[1]=i->s_out_buffer.u4_min_out_buf_size[2]=pixels/4;
 rc=ih264d_api_function(d->h,&ip,&op);
 if(rc||o->u4_error_code||!((o->u4_pic_wd==720&&o->u4_pic_ht==432)||(o->u4_pic_wd==800&&o->u4_pic_ht==480&&d->capacity>=576000))||
 (!header&&(o->u4_pic_wd!=d->width||o->u4_pic_ht!=d->height))||o->u4_num_bytes_consumed!=n||(!header&&!o->u4_output_present)){
 fprintf(stderr,"decode_fail rc=%d error=%x consumed=%u/%u size=%ux%u out=%u\n",rc,o->u4_error_code,o->u4_num_bytes_consumed,(unsigned)n,o->u4_pic_wd,o->u4_pic_ht,o->u4_output_present);
 d->failed=1;return -1;}
 if(header){d->width=o->u4_pic_wd;d->height=o->u4_pic_ht;return 0;}
 pic.i420=d->image;pic.visible_width=pic.width=d->width;pic.visible_height=pic.height=d->height;
 if(!d->frames)fprintf(stderr,"decoder_first_picture=1 bytes=%u peak=%u\n",(unsigned)n,d->peak);
 if(d->out(d->ctx,&pic))return -1;
 d->frames++;return 0;
}
static int config(void *v,const mmi_avc_config *c,const unsigned char *s,size_t n){
 struct cp_h264 *d=v;
 ih264d_create_ip_t ip;memset(&ip,0,sizeof ip);ih264d_create_op_t op;memset(&op,0,sizeof op);
 ivd_create_ip_t *i=&ip.s_ivd_create_ip_t;
 ih264d_ctl_set_num_cores_ip_t ci;memset(&ci,0,sizeof ci);ih264d_ctl_set_num_cores_op_t co;memset(&co,0,sizeof co);
 end(d);d->configured=0;
 if(!d->image||!s||n<8||s[5]!=c->profile||s[7]!=c->level||c->sps_count!=1||c->pps_count!=1||(c->profile!=100&&c->profile!=66)||(c->level!=30&&c->level!=31)||n>2048||d->failed)return -1;
 i->u4_size=sizeof ip;i->e_cmd=IVD_CMD_CREATE;i->e_output_format=IV_YUV_420P;
 i->pf_aligned_alloc=getmem;i->pf_aligned_free=dropmem;i->pv_mem_ctxt=d;
 op.s_ivd_create_op_t.u4_size=sizeof op;
 if(ih264d_api_function(NULL,&ip,&op)){fprintf(stderr,"decoder_create_error=%x\n",op.s_ivd_create_op_t.u4_error_code);return -1;}
 d->h=op.s_ivd_create_op_t.pv_handle;d->h->pv_fxns=ih264d_api_function;d->h->u4_size=sizeof(iv_obj_t);
 ci.u4_size=sizeof ci;ci.e_cmd=IVD_CMD_VIDEO_CTL;ci.e_sub_cmd=(IVD_CONTROL_API_COMMAND_TYPE_T)IH264D_CMD_CTL_SET_NUM_CORES;
 ci.u4_num_cores=1;co.u4_size=sizeof co;
 if(ih264d_api_function(d->h,&ci,&co)||mode(d,1)||decode(d,s,n,1)||mode(d,0))return -1;
 fprintf(stderr,"video_backend=libavc profile=%u level=%u width=%u height=%u\n",c->profile,c->level,d->width,d->height);
 d->configured=1;return 0;
}
int cp_h264_feed(struct cp_h264 *d,const unsigned char *s,size_t n){return d&&d->configured?decode(d,s,n,0):-1;}
static int frame(void *v,const unsigned char*s,size_t n,uint64_t t){(void)t;return cp_h264_feed(v,s,n);}
int cp_h264_flush(struct cp_h264 *d){return !d||d->failed?-1:0;}
int cp_h264_screen_decoder(struct cp_h264 *d,struct cp_screen_decoder *o){
 if(!d||!o)return -1;
 o->context=d;o->configure=config;o->frame=frame;return 0;
}

#include "fixture.h"
static int verify_picture(void *v,const struct cp_h264_picture *p){
 unsigned *count=v,i,val=2166136261u;
 if(*count>=2||p->width!=800||p->height!=480)return -1;
 for(i=0;i<576000;i++)val=(val^p->i420[i])*16777619u;
 if(val!=check[*count])return -1;
 ++*count;return 0;
}
int rx15_decode_check(void){
 unsigned count=0;
 mmi_avc_config meta={100,0,31,4,1,1,0};
 struct cp_h264 *d=cp_h264_create(verify_picture,&count);
 unsigned char *work=malloc(576064);
 int ok=d&&work&&!cp_h264_workspace(d,work,576064)&&
   !config(d,&meta,cfg,sizeof cfg)&&!cp_h264_feed(d,idr,sizeof idr)&&
   !cp_h264_feed(d,pred,sizeof pred)&&count==2;
 cp_h264_destroy(d);free(work);
 printf("rx15_decoder_check=%s pictures=%u\n",ok?"pass":"fail",count);
 return ok?0:-1;
}
