/* SPDX-License-Identifier: GPL-3.0-only
 * No physical network. Run the real listener and stack on a loopback netif. */
#include <assert.h>
#include <stdio.h>
#include "lwip/init.h"
#include "lwip/tcp.h"
#include "lwip/timeouts.h"
#include "lwip/ip6.h"
#include "lwip_channel.h"
#include "native/src/airplay.c"
static u32_t stamp=100;
u32_t sys_now(void){return stamp;}
static unsigned requests,responses;
static struct mmi_lwip_channel *listener;
static err_t init_local(struct netif *n){
 n->name[0]='l';n->name[1]='t';n->mtu=1500;return ERR_OK;
}
static int test_data(void *ctx,const unsigned char *b,size_t n){
 (void)ctx;assert(n==4&&!memcmp(b,"test",4));++requests;
 return mmi_lwip_send(listener,(const unsigned char *)"done",4);
}
static err_t received(void *arg,struct tcp_pcb *c,struct pbuf *p,err_t e){
 char b[4];(void)arg;assert(e==ERR_OK);
 if(!p)return ERR_OK;
 assert(p->tot_len==4&&pbuf_copy_partial(p,b,4,0)==4&&!memcmp(b,"done",4));
 tcp_recved(c,4);pbuf_free(p);++responses;return ERR_OK;
}
static err_t connected(void *arg,struct tcp_pcb *c,err_t e){
 (void)arg;assert(e==ERR_OK);
 tcp_recv(c,received);
 assert(tcp_write(c,"test",4,TCP_WRITE_FLAG_COPY)==ERR_OK);
 return tcp_output(c);
}
int main(void){
 struct netif n={0};struct tcp_pcb *client;ip_addr_t local;
 struct mmi_lwip_ops ops={0};struct cp_airplay before={0},after={0};int i;
 /* A five second display setup must not consume the first five seconds
  * of the 30 second control window. Both clocks use the production tick. */
 before.previous=before.now=100;after.previous=after.now=5100;
 assert(cp_airplay_tick(&before,30100)<0 && before.failed);
 assert(!cp_airplay_tick(&after,30100) && !cp_airplay_tick(&after,35099));
 assert(cp_airplay_tick(&after,35100)<0 && after.failed);
 lwip_init();assert(netif_add_noaddr(&n,NULL,init_local,ip6_input));
 n.hwaddr_len=6;n.hwaddr[0]=2;n.hwaddr[5]=1;
 netif_set_default(&n);netif_create_ip6_linklocal_address(&n,1);
 netif_ip6_addr_set_state(&n,0,IP6_ADDR_PREFERRED);
 netif_set_up(&n);netif_set_link_up(&n);
 ip_addr_copy_from_ip6(local,*netif_ip6_addr(&n,0));
 ops.data=test_data;
 listener=mmi_lwip_listen(&n,netif_ip6_addr(&n,0),0,&ops);
 assert(listener&&mmi_lwip_port(listener)&&!mmi_lwip_admitted(listener));
 client=tcp_new_ip_type(IPADDR_TYPE_V6);assert(client);
 tcp_bind_netif(client,&n);
 assert(tcp_connect(client,&local,(u16_t)mmi_lwip_port(listener),connected)==ERR_OK);
 for(i=0;i<200&&!responses;++i){
   netif_poll(&n);assert(!mmi_lwip_step(listener));stamp+=5;sys_check_timeouts();
 }
 assert(mmi_lwip_admitted(listener)&&!mmi_lwip_rejected(listener)&&requests==1&&responses==1);
 mmi_lwip_destroy(listener);netif_poll(&n);netif_remove(&n);
 puts("local listener and control idle boundary passed");return 0;
}
