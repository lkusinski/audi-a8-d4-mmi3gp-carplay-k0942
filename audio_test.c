#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef int ip6_addr_t;
struct pcm_output {int on;};
static struct pcm_output pcm;
static unsigned fail,block,playing=1,received,badwrite;
static int cp_airplay_playing(void *s){return playing;}
static struct pcm_output *pcm_open_media(unsigned hz,unsigned *frag){
 assert(hz==44100||hz==48000);if(fail)return NULL;*frag=1024;pcm.on=1;return &pcm;
}
static void pcm_close_media(struct pcm_output *p){if(p)p->on=0;}
static int pcm_write_media(struct pcm_output *p,void *data,size_t n){
 assert(p->on&&n);if(block)return 0;if(badwrite)return -1;
 if(n>512)n=512;
 for(int i=0;i<n;i++)assert(((unsigned char*)data)[i]==((received+i)&255));
 received+=n;return n;
}
#include "audio_mock.inc"
int main(void){
 struct mmi_music m={0};m.data=(void*)&m;m.rate=44100;
 for(unsigned i=0;i<sizeof m.queue;i++)m.queue[i]=i;
 m.queued=24576;block=1;mmi_music_step(&m,100);assert(!received&&m.queued==24576);
 block=0;mmi_music_step(&m,102);assert(received==16384&&m.queued==8192);
 mmi_music_step(&m,104);assert(m.queued==0&&received==24576);
 playing=0;mmi_music_step(&m,105);assert(!pcm.on&&!m.offset);
 playing=1;m.rate=48000;fail=1;m.queued=1024;mmi_music_step(&m,120);assert(!m.failed&&m.retry_at==420);
 m.queued=1024;mmi_music_step(&m,380);assert(!m.queued&&!m.pcm);
 fail=0;m.queued=1024;mmi_music_step(&m,450);assert(received==25600);
 badwrite=1;m.queued=1024;mmi_music_step(&m,470);assert(!m.pcm&&!m.queued&&m.retries==2);
 fail=1;m.queued=1024;mmi_music_step(&m,810);m.queued=1024;mmi_music_step(&m,1300);assert(m.failed&&m.retries==4);
 puts("PASS stereo, partial write, block, drain, stop, reopen, bounded retry");
}
