#define _QNX_SOURCE 1
/* Local video experiment: owned surfaces only, observed-state restoration. */
#define _POSIX_C_SOURCE 200112L
#include <stdint.h>
#include "gf_stream.h"
#include "oem_player.h"
#include <dlfcn.h>
#include <spawn.h>
#include <sys/neutrino.h>
#include <sys/wait.h>
#include <devctl.h>
#include <time.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/utsname.h>

#define printf(...) fprintf(stderr,__VA_ARGS__)
#define puts(s) fprintf(stderr,"%s\n",s)
static uint32_t step(uint32_t c,unsigned char b) {
 unsigned i;c^=(uint32_t)b<<24;for(i=0;i<8;i++)c=(c<<1)^((c&UINT32_C(0x80000000))?UINT32_C(0x04c11db7):0);return c;
}

#define TEST_ID 5066057
static int timeout_message(void) {
 uint64_t t=UINT64_C(500000000);
 return TimerTimeout(CLOCK_MONOTONIC,_NTO_TIMEOUT_SEND|_NTO_TIMEOUT_REPLY,NULL,&t,NULL);
}
static int snapshot(char *s,size_t size) {
 int fd;ssize_t n;fd=open("/dev/layermanager",O_RDONLY|O_NONBLOCK);if(fd<0)return -1;
 if(timeout_message()==-1){close(fd);return -1;}n=read(fd,s,size-1);close(fd);
 if(n<=0 || (size_t)n>=size-1)return -1;s[n]=0;
 return strstr(s,"Displayables")&&strstr(s,"Displays")?0:-1;
}
static int control(uint32_t cmd,void *p,size_t size) {
 int fd,rc;fd=open("/dev/layermanager",O_RDWR|O_NONBLOCK);if(fd<0)return -1;
 if(timeout_message()==-1){close(fd);return -1;}rc=devctl(fd,(int)cmd,p,size,NULL);close(fd);return rc;
}


static uint32_t original_id;
static int show_one(uint32_t id) {uint32_t p[3]={0,1,0};p[2]=id;return control(UINT32_C(0x800c0505),p,12);}
static uint32_t load32(const unsigned char *p) {return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t now_ns(void) {struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000000000+(unsigned)t.tv_nsec;}
static unsigned char clamp8(int x) {return x<0?0:x>255?255:(unsigned char)x;}
static struct backend {
 void *lib,*dev,*surface[2],*ctx[2];int sid[2],shown;unsigned frames;uint64_t started;
 unsigned char *rgba;
 int fast;void *src,*sc;
 uint64_t convert_ns,draw_ns,upload_ns;
 int (*create)(void **,void *,int,int,uint32_t,const void *,unsigned);
 int (*scale)(void *,void *,void *,int,int,int,int,int,int,int,int);
 int (*dev_attach)(void **,const char *,void *);void (*dev_detach)(void *);
 int (*surface_attach)(void **,void *,uint32_t);void (*surface_free)(void *);void *(*surface_info)(void *,void *);
 int (*context_create)(void **);void (*context_free)(void *);int (*context_surface)(void *,void *);
 int (*begin)(void *);void (*end)(void *);int (*finish)(void *);
 int (*image)(void *,const unsigned char *,uint32_t,unsigned,int,int,unsigned,unsigned,unsigned);
} g;
static int display_error(const char *step_name,int rc){
 fprintf(stderr,"display_failure=%s rc=%d\n",step_name,rc);return -1;
}
static int foreground(const char *,uint32_t *);
static int guard_alive(void);
static int layers_clear(const char *display){
 int i;
 for(i=1;i<8;i++){
  char name[40];const char *nl,*na,*line;
  snprintf(name,sizeof name,"Layer %d -> gf index:",i);
  line=strstr(display,name);
  if(!line)return display_error("layer_layout",i);
  nl=strchr(line,10);na=strstr(line,"state: not attached");
  if(!nl||!na||na>nl)return display_error("layer_busy",i);
 }
 return 0;
}
static int still_original(void){
 static char state[32768];uint32_t id;const char *d;
 if(snapshot(state,sizeof state))return display_error("present_snapshot",0);
 d=strstr(state,"The displays are not locked");
 if(!d||foreground(d,&id)||id!=original_id)return display_error("foreground_changed",0);
 if(!strstr(state,"Displayable id: 5066057\n"))return display_error("display_lost",0);
 return layers_clear(d);
}
/* Separate source and destination. The GF driver chooses acceleration.
 * The CPU fallback writes sixty rows per upload.
 * Never reuse the staging bytes before draw_finish. */
static void choose_scale(void){
 void *a=dlsym(g.lib,"gf_surface_create"),*b=dlsym(g.lib,"gf_draw_blitscaled");
 if(a&&b&&sizeof(a)==sizeof(g.create)&&sizeof(b)==sizeof(g.scale)){
  memcpy(&g.create,&a,sizeof a);memcpy(&g.scale,&b,sizeof b);
  if(!g.create(&g.src,g.dev,720,432,0x1420,NULL,0)&&g.src&&
     !g.context_create(&g.sc)&&g.sc&&!g.context_surface(g.sc,g.src)){
   g.fast=1;puts("display_scale=gf_candidate target=800x480");return;
  }
 }
 puts("display_scale=cpu_tiles target=800x480");
}
/* Keep all luma samples. One chroma pair serves a 2x2 pixel block.
 * Stage up to 72 source rows or 60 output rows before reuse. */
/* Full 8-bit YUV gives channels between -277 and 534.
 * Bias the table once instead of branching on each colour component. */
static unsigned char saturate[896];
static void prepare_rgb(void){
 unsigned i;if(saturate[895])return;
 for(i=0;i<896;i++)saturate[i]=clamp8((int)i-320);
}
static __inline__ __attribute__((always_inline)) uint32_t rgb(unsigned y,int blue,int green,int red){
 int c=298*(int)y+(320*256-4640);
 return UINT32_C(0xff000000)|saturate[(c+blue)>>8]|
  ((uint32_t)saturate[(c+green)>>8]<<8)|((uint32_t)saturate[(c+red)>>8]<<16);
}
static void native_rows(const struct cp_h264_picture *p,unsigned first,unsigned count){
 unsigned y,x,w=p->width,area=w*p->height;
 uint32_t *dst=(uint32_t*)g.rgba;prepare_rgb();
 for(y=first;y<first+count;y+=2){
  const unsigned char *l=p->i420+y*w,*u=p->i420+area+y*w/4,*v=u+area/4;
  for(x=0;x<w;x+=2){
   int d=(int)*u++-128,e=(int)*v++-128,b=516*d,a=-100*d-208*e,r=409*e;
   dst[x]=rgb(l[x],b,a,r);dst[x+1]=rgb(l[x+1],b,a,r);
   dst[w+x]=rgb(l[w+x],b,a,r);dst[w+x+1]=rgb(l[w+x+1],b,a,r);
  }
  dst+=2*w;
 }
}
static void full_rows(const struct cp_h264_picture *p,unsigned first){
 unsigned y,x,w=p->width,area=w*p->height;
 uint32_t *dst=(uint32_t*)g.rgba;prepare_rgb();
 if(w==800){native_rows(p,first,60);return;}
 for(y=first;y<first+60;y++){
  unsigned sy=y*9/10;
  const unsigned char *l=p->i420+sy*w,*u=p->i420+area+(sy/2)*(w/2),*v=u+area/4;
  for(x=0;x<720;x++){
   int d=(int)u[x>>1]-128,e=(int)v[x>>1]-128;
   uint32_t pix=rgb(l[x],516*d,-100*d-208*e,409*e);
   *dst++=pix;if(x%9==0)*dst++=pix;
  }
 }
}

static int upload(void *ctx,unsigned width,unsigned y,unsigned height){
 int rc;uint64_t start=now_ns();
 if(g.begin(ctx))return -1;
 rc=g.image(ctx,g.rgba,0x1420,width*4,0,y,width,height,0);
 if(!rc)rc=g.finish(ctx);
 g.end(ctx);g.upload_ns+=now_ns()-start;return rc;
}
static int paint(void *ctx,const struct cp_h264_picture *p){
 unsigned y;int rc;uint64_t t=now_ns(),a;
 if(!g.frames)printf("detail_input=%ux%u target=800x480\n",p->width,p->height);
 if(p->width!=720)g.fast=0;
 if(g.fast){
  for(y=0;y<432;y+=72){
   t=now_ns();native_rows(p,y,72);a=now_ns();g.convert_ns+=a-t;
   rc=upload(g.sc,720,y,72);if(rc)break;
  }
  if(!rc){
   if(g.begin(ctx))return display_error("scale_begin",0);
   rc=g.scale(ctx,g.src,NULL,0,0,719,431,0,0,799,479);
   if(!rc)rc=g.finish(ctx);
   g.end(ctx);
  }
  if(!rc){if(!g.frames)puts("display_scale=gf_scaled");return 0;}
  printf("display_scale=cpu_tiles gf_rc=%d\n",rc);g.fast=0;
 }
 for(y=0;y<480;y+=60){
  t=now_ns();full_rows(p,y);g.convert_ns+=now_ns()-t;
  rc=upload(ctx,800,y,60);
  if(rc)return display_error("draw_image",rc);
 }
 return 0;
}

static int frame(void *unused,const struct cp_h264_picture *p) {
 struct {uint32_t v[4],guard;} vfb={{TEST_ID,UINT32_C(0xffffffff),0,0},UINT32_C(0xa55a5aa5)};
 union {uint32_t align;unsigned char b[128];} info;
 uint64_t start=now_ns();unsigned i;int slot;uint32_t id=TEST_ID;
 (void)unused;
 if(p->visible_width!=p->width||p->visible_height!=p->height||p->left||p->top||!((p->width==800&&p->height==480)||(p->width==720&&p->height==432)))return display_error("picture_shape",0);
 if(control(UINT32_C(0xc0100503),vfb.v,16)||vfb.guard!=UINT32_C(0xa55a5aa5))return display_error("draw_buffer",0);
 slot=(int)vfb.v[1]==g.sid[0]?0:(int)vfb.v[1]==g.sid[1]?1:-1;if(slot<0)return display_error("surface_slot",0);
 if(!g.surface[slot]) {
  if(g.surface_attach(&g.surface[slot],g.dev,vfb.v[1])||!g.surface[slot])return display_error("surface_attach",0);
  memset(info.b,0xa5,128);if(g.surface_info(g.surface[slot],info.b)!=info.b)return display_error("surface_info",0);
  for(i=44;i<128;i++)if(info.b[i]!=0xa5)return display_error("surface_guard",0);
  if(load32(info.b)!=vfb.v[1]||load32(info.b+4)!=800||load32(info.b+8)!=480||load32(info.b+12)!=0x1420||load32(info.b+16)<3200)return display_error("surface_geometry",0);
  if(g.context_create(&g.ctx[slot])||!g.ctx[slot]||g.context_surface(g.ctx[slot],g.surface[slot]))return display_error("context",0);
 }
 if(paint(g.ctx[slot],p))return -1;
 if(control(UINT32_C(0x80040504),&id,4))return display_error("swap",0);
 if(!g.shown){if(still_original()||!guard_alive())return -1;g.shown=1;if(show_one(TEST_ID))return display_error("show",0);puts("display_frame_visible=1 source=decoder");}
 g.draw_ns+=now_ns()-start;
 ++g.frames;
 if(g.frames%30==0)printf("render_frames=%u elapsed_ms=%u render_ms=%u convert_ms=%u upload_ms=%u gf_scale=%d\n",g.frames,(unsigned)((now_ns()-g.started)/1000000),(unsigned)(g.draw_ns/1000000),(unsigned)(g.convert_ns/1000000),(unsigned)(g.upload_ns/1000000),g.fast);
 if(g.frames%15==0)printf("video_frames_presented=%u\n",g.frames);

 return 0;
}

static char saved_state[32768];static int registered,cleanup_result;
static long manager_pid;static pid_t restore_guard=-1;
static int continuous,guard_writer=-1;
static int foreground(const char *snapshot_text,uint32_t *id){
 const char *row=strstr(snapshot_text,"Layer 0 -> gf index: 7, state: attached to displayable:");
 unsigned current;
 if(!row||sscanf(row,"Layer 0 -> gf index: 7, state: attached to displayable: %u",&current)!=1)return -1;
 *id=(uint32_t)current;return 0;
}
/* On normal teardown the parent releases its display before closing the pipe.
 * On process exit the OS closes the writer even if the parent could not clean up. */
static int video_layer,vcap_on;
static int capture(int on){
 int data[2]={1,on},zero=0,rc;
 int fd=open("/dev/videoctrl",O_RDWR|O_NONBLOCK);if(fd<0)return -1;
 rc=timeout_message()==-1||devctl(fd,0x80080501,data,8,NULL);
 if(timeout_message()==-1||devctl(fd,0x8008050b,data,8,NULL))rc=-1;
 if(timeout_message()==-1||devctl(fd,0x80040507,&zero,4,NULL))rc=-1;
 close(fd);return rc;
}
/* Command pipe on child stdin, acknowledgements on stdout. An idle
 * child never opens a display. Only the verified original owner is restored. */
#define ORIGINAL_DISPLAY 16u
static int guard_armed,guard_ack=-1;
/* Check the owned PID before presenting. Do not signal a reaped PID. */
static int guard_alive(void){
 int status;pid_t rc;
 if(restore_guard<=0)return 0;
 do{rc=waitpid(restore_guard,&status,WNOHANG);}while(rc<0&&errno==EINTR);
 if(rc==0)return 1;
 if(rc==restore_guard||errno==ECHILD)restore_guard=-1;
 cleanup_result=-1;
 display_error("guard_lost",rc<0?errno:0);
 return 0;
}
static int write_byte(int fd,char msg){
 ssize_t n;
 do{n=write(fd,&msg,1);}while(n<0&&errno==EINTR);
 return n==1?0:-1;
}
static int wait_ack(char expected){
 unsigned i;char msg;
 for(i=0;i<150;i++){
  struct timespec delay={0,20000000};
  ssize_t n=read(guard_ack,&msg,1);
  if(n==1)return msg==expected?0:display_error("guard_protocol",0);
  if(!n)return display_error("guard_eof",0);
  if(errno!=EAGAIN&&errno!=EINTR)return display_error("guard_read",errno);
  nanosleep(&delay,NULL);
 }
 return display_error("guard_timeout",0);
}
static int notify_guard(char msg){
 struct sigaction ignore,prior;int err,rc;
 if(guard_writer<0||guard_ack<0)return display_error("guard_missing",0);
 memset(&ignore,0,sizeof ignore);ignore.sa_handler=SIG_IGN;sigemptyset(&ignore.sa_mask);
 if(sigaction(SIGPIPE,&ignore,&prior))return display_error("guard_signal",errno);
 rc=write_byte(guard_writer,msg);err=errno;
 if(sigaction(SIGPIPE,&prior,NULL))return display_error("guard_signal_restore",errno);
 if(rc)return display_error("guard_write",err);
 if(wait_ack(msg))return -1;
 guard_armed=msg=='S'||msg=='V';return 0;
}
int mmi_gf_guard_worker(int keep_running){
 static char observed[32768];char active=0,msg;
 uint32_t id=TEST_ID,current;unsigned elapsed=0;
 signal(SIGALRM,SIG_DFL);alarm(0);signal(SIGPIPE,SIG_IGN);
 if(write_byte(1,'R'))return 1;
 for(;;){
  ssize_t n=read(0,&msg,1);
  if(n==1){
   if(msg=='D'){active=0;elapsed=0;}
   else if((msg=='S'||msg=='V')&&!active)active=msg;
   else if(msg!='P'||active)break;
   if(!keep_running&&fcntl(0,F_SETFL,active?O_NONBLOCK:0)<0)break;
   if(write_byte(1,msg))break;
   continue;
  }
  if(!n)break;
  if(errno==EINTR)continue;
  if(!active||keep_running||errno!=EAGAIN||elapsed>=800)break;
  {struct timespec delay={0,10000000};nanosleep(&delay,NULL);}
  elapsed++;
 }
 close(0);close(1);
 if(!active)return 0;
 alarm(4);
 if(snapshot(observed,sizeof observed))return 1;
 if(!strstr(observed,"Displayable id: 5066057\n"))return 0;
 if(foreground(observed,&current))return 1;
 if(current==TEST_ID&&active=='V')capture(0);
 if(current==TEST_ID&&show_one(ORIGINAL_DISPLAY))return 1;
 return control(UINT32_C(0x80040501),&id,4)?1:0;
}
static void finish_guard(void){
 int status=0;pid_t waited=0;unsigned i;
 if(guard_writer>=0){close(guard_writer);guard_writer=-1;}
 if(guard_ack>=0){close(guard_ack);guard_ack=-1;}
 if(restore_guard<=0)return;
 for(i=0;i<300;i++){
  struct timespec delay={0,20000000};
  waited=waitpid(restore_guard,&status,WNOHANG);
  if(waited>0||(waited<0&&errno!=EINTR))break;
  nanosleep(&delay,NULL);
 }
 if(i==300){
  cleanup_result=-1;
  if(!kill(restore_guard,SIGKILL)){
   do{waited=waitpid(restore_guard,&status,0);}while(waited<0&&errno==EINTR);
  }
 }
 if(waited!=restore_guard||!WIFEXITED(status)||WEXITSTATUS(status))cleanup_result=-1;
 restore_guard=-1;guard_armed=0;
}
int mmi_gf_prepare_guard(const char *path,int keep_running){
 int cmd[2],ack[2],map[3],err;pid_t child;
 char *args[3],*env[1]={NULL};
 if(!path||*path!='/')return display_error("guard_path",0);
 if(restore_guard>0||guard_writer>=0)return display_error("guard_duplicate",0);
 /* An inherited explicit SIG_IGN on SIGCHLD prevents waitpid from
  * confirming the worker's exit. No child has been started here yet. */
 {
  struct sigaction sa;
  memset(&sa,0,sizeof sa);sa.sa_handler=SIG_DFL;sigemptyset(&sa.sa_mask);
  if(sigaction(SIGCHLD,&sa,NULL))return display_error("guard_sigchld",errno);
 }
 if(pipe(cmd))return display_error("guard_pipe",errno);
 if(pipe(ack)){err=errno;close(cmd[0]);close(cmd[1]);return display_error("guard_reply_pipe",err);}
 if(fcntl(cmd[1],F_SETFD,FD_CLOEXEC)<0||fcntl(ack[0],F_SETFD,FD_CLOEXEC)<0||
    fcntl(ack[0],F_SETFL,O_NONBLOCK)<0){
  err=errno;close(cmd[0]);close(cmd[1]);close(ack[0]);close(ack[1]);
  return display_error("guard_flags",err);
 }
 map[0]=cmd[0];map[1]=ack[1];map[2]=2;
 args[0]=(char*)path;args[1]=keep_running?"--display-guard":"--display-guard-trial";args[2]=NULL;
 child=spawn(path,3,map,NULL,args,env);err=errno;
 close(cmd[0]);close(ack[1]);
 if(child<=0){close(cmd[1]);close(ack[0]);return display_error("guard_spawn",err);}
 guard_writer=cmd[1];guard_ack=ack[0];restore_guard=child;
 if(wait_ack('R')||notify_guard('P')){finish_guard();return -1;}
 puts("display_guard=spawn_ready revision=rx22");return 0;
}

static int fingerprint(void) {
 struct utsname u;char path[80];unsigned j;int fd;unsigned char bytes[2048];
 uint32_t left=210540,crc=0,tail;ssize_t n;
 if(uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785")||manager_pid<2||manager_pid>100000000)return -1;
 snprintf(path,sizeof(path),"/proc/%ld/as",manager_pid);fd=open(path,O_RDONLY);if(fd<0)return -1;
 if(lseek(fd,(off_t)UINT32_C(134479872),SEEK_SET)==(off_t)-1){close(fd);return -1;}
 while(left){n=read(fd,bytes,left>sizeof(bytes)?sizeof(bytes):left);if(n<=0){close(fd);return -1;}for(j=0;j<(unsigned)n;j++)crc=step(crc,bytes[j]);left-=(uint32_t)n;}
 close(fd);tail=210540;while(tail){crc=step(crc,(unsigned char)tail);tail>>=8;}crc=~crc;
 printf("stream_lmgr_rx_match=%u\n",crc==UINT32_C(3294353172));return crc==UINT32_C(3294353172)?0:-1;
}
static int stream_open(void *unused,unsigned width,unsigned height) {
 char *display;const char *line,*f,*b,*limit;uint32_t observed;int i;
 struct {uint32_t v[5],guard;} req={{TEST_ID,800,480,2,0},UINT32_C(0xa55a5aa5)};
 union {uint32_t align;unsigned char b[128];} info;
 static char during[32768];(void)unused;
 if(!((width==800&&height==480)||(width==720&&height==432)))return display_error("dimensions",0);
 if(fingerprint())return display_error("manager",0);
 if(snapshot(saved_state,sizeof(saved_state)))return display_error("snapshot",0);
 if(strstr(saved_state,"Displayable id: 5066057\n"))return display_error("already_registered",0);
 display=strstr(saved_state,"The displays are not locked");if(!display)return display_error("locked",0);
 if(foreground(display,&observed))return display_error("foreground_layout",0);
 if(layers_clear(display))return -1;
 if(observed!=ORIGINAL_DISPLAY)return display_error("foreground_busy",0);
 if(video_layer){req.v[1]=800;req.v[2]=480;req.v[3]=0x101;}
 original_id=observed;
 if(cleanup_result||guard_armed)return display_error("guard_state",0);
 if(notify_guard(video_layer?'V':'S'))return -1;
 i=control(UINT32_C(0xc0140500),req.v,20);
 if(i)return display_error("register",i);
 if(!req.v[4])return display_error("registration_response",0);
 registered=1;
 if(req.guard!=UINT32_C(0xa55a5aa5)||snapshot(during,sizeof(during)))return display_error("registered_snapshot",0);
 line=strstr(during,"Displayable id: 5066057\n");if(!line)return display_error("registration_missing",0);
 if(video_layer){
  uint32_t current;
  if(!guard_alive()||foreground(during,&current)||current!=original_id)return display_error("video_foreground",0);
  g.shown=1;g.started=now_ns();return show_one(TEST_ID);
 }
 limit=strstr(line+1,"Displayable id:");
 f=strstr(line,"Front surface uid:");b=strstr(line,"Back surface uid:");if(!f||!b)return display_error("surface_missing",0);
 if(limit&&(f>=limit||b>=limit))return display_error("surface_boundary",0);
 f=strstr(f,"sid:");b=strstr(b,"sid:");if(!f||!b||(limit&&(f>=limit||b>=limit))||sscanf(f,"sid: %d",&g.sid[0])!=1||sscanf(b,"sid: %d",&g.sid[1])!=1||g.sid[0]<0||g.sid[1]<0||g.sid[0]==g.sid[1])return display_error("surface_ids",0);
 g.rgba=malloc(720*72*4);if(!g.rgba)return display_error("rgba_memory",0);
 g.lib=dlopen("/usr/lib/libgf.so.1",RTLD_NOW|RTLD_LOCAL);if(!g.lib)return display_error("libgf",0);
#define FN(var,name) do {void *sym=dlsym(g.lib,name);if(sizeof(g.var)!=sizeof(sym))return display_error("symbol_size",0);memcpy(&g.var,&sym,sizeof(g.var));if(!g.var)return display_error(name,0);} while(0)
 FN(dev_attach,"gf_dev_attach");FN(dev_detach,"gf_dev_detach");FN(surface_attach,"gf_surface_attach_by_sid");FN(surface_free,"gf_surface_free");FN(surface_info,"gf_surface_get_info");FN(context_create,"gf_context_create");FN(context_free,"gf_context_free");FN(context_surface,"gf_context_set_surface");FN(begin,"gf_draw_begin");FN(end,"gf_draw_end");FN(finish,"gf_draw_finish");FN(image,"gf_draw_image");
#undef FN
 memset(info.b,0xa5,sizeof(info.b));i=g.dev_attach(&g.dev,"10de,0187,0",info.b);if(i||!g.dev)return display_error("dev_attach",i);
 for(i=36;i<128;i++)if(info.b[i]!=0xa5)return display_error("dev_guard",0);
 if(width==720)choose_scale();puts("display_open=gf_ready");g.started=now_ns();return g.started?0:display_error("clock",0);
}
static int stream_picture(void *unused,const struct cp_h264_picture *p) {
 uint64_t now=now_ns();if(!now||now<g.started||(!continuous&&now-g.started>=UINT64_C(5000000000)))return -1;
 if(g.shown&&!guard_alive())return -1;
 return frame(unused,p);
}
static void stream_close(void *unused) {
 static char after[32768];uint32_t id=TEST_ID,current=0,expected=original_id;int i,restore=0,unregister=0;char *a,*b;(void)unused;
 if(g.shown){
  if(snapshot(after,sizeof after)||foreground(after,&current))restore=-1;
  else if(current==TEST_ID){if(vcap_on&&capture(0))restore=-1;if(show_one(original_id))restore=-1;}
  else expected=current;
 }
 for(i=0;i<2;i++){if(g.ctx[i]&&g.context_free)g.context_free(g.ctx[i]);if(g.surface[i]&&g.surface_free)g.surface_free(g.surface[i]);}
 if(g.sc&&g.context_free)g.context_free(g.sc);
 if(g.src&&g.surface_free)g.surface_free(g.src);
 if(g.dev&&g.dev_detach)g.dev_detach(g.dev);if(g.lib)dlclose(g.lib);free(g.rgba);
 if(registered){unregister=control(UINT32_C(0x80040501),&id,4);a=strstr(saved_state,"The displays are not locked");
  if(snapshot(after,sizeof(after))||(b=strstr(after,"The displays are not locked"))==NULL||!a||
     (continuous?(foreground(after,&current)||current!=expected):strcmp(a,b))||strstr(after,"Displayable id: 5066057\n"))cleanup_result=-1;
 }
 if(restore||unregister)cleanup_result=-1;
 if(guard_armed&&!cleanup_result&&notify_guard('D'))cleanup_result=-1;
 printf("stream_display_close restore_rc=%d unregister_rc=%d cleanup_verified=%u\n",restore,unregister,cleanup_result==0);
 memset(&g,0,sizeof(g));registered=0;
}
int mmi_panel_owned(void){
 static char state[32768];uint32_t current;
 return registered&&g.shown&&(video_layer||g.frames)&&guard_alive()&&
  !snapshot(state,sizeof state)&&strstr(state,"The displays are not locked")&&
  !foreground(state,&current)&&current==TEST_ID;
}
int mmi_vcap_owned(void){
 static char state[32768];uint32_t current;
 return video_layer&&registered&&!snapshot(state,sizeof state)&&strstr(state,"The displays are not locked")&&
  !foreground(state,&current)&&current==TEST_ID;
}
int mmi_vcap_enable(void){
 if(!mmi_vcap_owned())return -1;
 vcap_on=1;return capture(1);
}
int mmi_vcap_close(void){
 if(video_layer)stream_close(NULL);
 video_layer=vcap_on=0;return cleanup_result;
}
int mmi_vcap_open(void){
 if(registered||g.lib||cleanup_result)return -1;
 video_layer=1;
 if(stream_open(NULL,720,432)){mmi_vcap_close();return -1;}
 return 0;
}
int mmi_gf_stream_output(long pid,struct mmi_video_output *output,int keep_running) {
 if(!output||pid<2||registered||g.lib)return -1;
 manager_pid=pid;continuous=keep_running;output->context=NULL;output->open=stream_open;output->picture=stream_picture;output->close=stream_close;return 0;
}
int mmi_gf_stream_cleanup_result(void){finish_guard();return cleanup_result;}
int mmi_gf_vcap_active(void){return video_layer&&vcap_on&&registered;}
int mmi_gf_stream_expired(void){uint64_t now;if(!g.started||continuous)return 0;now=now_ns();return !now||now<g.started||now-g.started>=UINT64_C(5000000000);}
