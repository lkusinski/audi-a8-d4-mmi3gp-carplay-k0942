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
