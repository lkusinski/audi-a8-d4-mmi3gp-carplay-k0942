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

#include "monocypher.h"
#include <stddef.h>
struct mmi_music {
    struct netif *net;
    ip6_addr_t peer;
    struct udp_pcb *data,*control;
    struct cp_airplay *session;
    struct pcm_output *pcm;
    uint64_t id;
    unsigned char key[32],packet[4096],samples[4096],queue[32768];
    unsigned fragment,offset,queued,remaining,received,dropped,written;
    unsigned last,rate,failed,retries,overruns;uint64_t retry_at;
};

static int receive_pcm(struct mmi_music *m,const unsigned char *p,unsigned n)
{
    unsigned seq,i,tail;
    unsigned char nonce[12]={0};
    crypto_aead_ctx cipher;
    int rc;
    if (n<=36 || n>sizeof m->packet || (n-36)%4 || p[0]!=0x80) return -1;
    seq=((unsigned)p[2]<<8)|p[3];
    if (m->received && ((seq-m->last-1)&65535u)>=32768u) return -1;
    memcpy(nonce+4,p+n-8,8);
    crypto_aead_init_ietf(&cipher,m->key,nonce);
    rc=crypto_aead_read(&cipher,m->samples,p+n-24,p+4,8,p+12,n-36);
    crypto_wipe(&cipher,sizeof cipher);
    if (rc) return -1;
    m->last=seq;
    if (!m->received++) printf("wired_music=first_valid_rtp rate=%u\n",m->rate);
    n-=36;
    if (n>sizeof m->queue-m->queued){m->overruns++;return -1;}
    if (m->offset+m->queued+n>sizeof m->queue) {
        memmove(m->queue,m->queue+m->offset,m->queued);
        m->offset=0;
    }
    tail=m->offset+m->queued;
    for (i=0;i<n;i+=2) {
        m->queue[tail+i]=m->samples[i+1];
        m->queue[tail+i+1]=m->samples[i];
    }
    m->queued+=n;
    return 0;
}

static void pcm_retry(struct mmi_music *m,uint64_t now){
 pcm_close_media(m->pcm);m->pcm=NULL;
 m->offset=m->queued=m->remaining=0;
 if(++m->retries>=4){m->failed=1;puts("wired_music=output_unavailable");}
 else{m->retry_at=now+300;puts("wired_music=retry");}
}
void mmi_music_step(struct mmi_music *m,uint64_t now)
{
    unsigned i;
    int rc;
    if (!m || !m->data || m->failed) return;
    if (!cp_airplay_playing(m->session)) {
        if(m->pcm){pcm_close_media(m->pcm);m->pcm=NULL;}
        m->offset=m->queued=m->remaining=0;
        return;
    }
    if(now<m->retry_at){m->queued=m->offset=0;return;}
    if(!m->queued)return;
    if (!m->pcm) {
        m->pcm=pcm_open_media(m->rate,&m->fragment);
        if (!m->pcm) { pcm_retry(m,now);return; }
    }
    for (i=0;i<32;i++) {
        if (!m->remaining) {
            if (m->queued<m->fragment) break;
            m->remaining=m->fragment;
        }
        rc=pcm_write_media(m->pcm,m->queue+m->offset,m->remaining);
        if (!rc) break;
        if (rc<0 || (unsigned)rc>m->remaining) {
            pcm_retry(m,now);
            break;
        }
        if (!m->written) puts("wired_music=first_pcm_write");
        m->written+=rc;
        m->offset+=rc;
        m->queued-=rc;
        m->remaining-=rc;
    }
}

int main(void){
 unsigned char plain[1024],pkt[1060]={128};int k,i;
 for(k=0;k<2;k++){
  struct mmi_music m={0};m.data=(void*)&m;m.rate=k?48000:44100;
  received=0;
  for(i=0;i<1024;i++)plain[i]=(i^1)&255;
  for(i=0;i<12;i++){
   unsigned char nonce[12]={0};crypto_aead_ctx c;
   nonce[4]=pkt[1052]=i+1;nonce[5]=pkt[1053]=k;
   pkt[3]=i;
   crypto_aead_init_ietf(&c,m.key,nonce);
   crypto_aead_write(&c,pkt+12,pkt+1036,pkt+4,8,plain,sizeof plain);
   assert(receive_pcm(&m,pkt,sizeof pkt)==0);
   assert(receive_pcm(&m,pkt,sizeof pkt)<0);
  }
  assert(m.queued==12288&&m.received==12);
  mmi_music_step(&m,1);assert(received==12288&&m.written==12288&&!m.queued);
  pcm_close_media(m.pcm);
 }
 puts("PASS synthetic RTP to mock PCM at both rates, stereo sample order and duplicates");
}
