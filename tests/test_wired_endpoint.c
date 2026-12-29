/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include "start_check.h"
#include "dns_counts.h"
#include <stdio.h>
#include "lwip/ip6_addr.h"
#include "native/src/wired.c"

static struct cp_wired w;
static const char device[]="02:00:00:00:AA:01";
static const unsigned char dummy[32]={0};

static void accept(const char *s,const char *expected)
{
    uint16_t id;
    size_t offset=0,len=0,inner=0,n=0;
    const unsigned char *v,*value;
    memset(&w,0,sizeof w);
    w.state=CP_W_AVAILABLE;
    w.available=1;
    assert(cp_wired_endpoint(&w,s,7000,dummy,"366.0",device)==0);
    assert(!cp_wired_repeat(&w));
    assert(w.announced && w.count==1 && w.state==CP_W_STARTED);
    assert(mmi_csm_param_next(w.start,w.start_length,&offset,&id,&v,&len)==1 && id==0);
    assert(mmi_csm_param_next(v,len,&inner,&id,&value,&n)==1 && id==0);
    assert(n==strlen(expected)+1 && !memcmp(value,expected,n));
    assert(mmi_csm_param_next(w.start,w.start_length,&offset,&id,&v,&len)==1 && id==2);
    assert(len==4 && v[0]==0 && v[1]==0 && v[2]==0x1b && v[3]==0x58);
    assert(mmi_csm_param_next(w.start,w.start_length,&offset,&id,&v,&len)==1 && id==3);
    assert(len==sizeof device && !memcmp(v,device,len));
    assert(mmi_csm_param_next(w.start,w.start_length,&offset,&id,&v,&len)==1 && id==4 && len==65);
    assert(mmi_csm_param_next(w.start,w.start_length,&offset,&id,&v,&len)==1 && id==5 && len==6);
    assert(offset==w.start_length);
    assert(cp_wired_endpoint(&w,s,7000,dummy,"366.0",device)!=0 && w.count==1);
    unsigned char original[2048]; size_t length=w.lengths[0];
    assert(length<=sizeof original); memcpy(original,w.queue[0],length);
    assert(!cp_wired_consume(&w));
    w.available=0;assert(!cp_wired_repeat(&w));w.available=1;
    assert(cp_wired_repeat(&w)==1 && w.count==1);
    assert(length==w.lengths[1] && !memcmp(original,w.queue[1],length));
    assert(!cp_wired_consume(&w) && !cp_wired_repeat(&w));
}
int main(void)
{
    unsigned char q[64]={0};
    struct dns_counts d={0};
    q[5]=45;q[13]=1;
    memcpy(q+20,"\010_AirPlay\004_tcp\005local",21);
    dns_count(&d,q,44);assert(!d.queries);
    dns_count(&d,q,45);assert(d.airplay==1);
    memcpy(q+21,"_carplay",8);dns_count(&d,q,45);assert(d.carplay==1);
    q[20]=192;dns_count(&d,q,45);assert(d.invalid==1);
    q[10]=128;dns_count(&d,q,45);assert(d.responses==1 && d.queries==3);
    memset(&d,0,sizeof d);
    q[10]=0;q[20]=8;q[13]=2;q[5]=60;
    memcpy(q+45,"\010_airplay\300\025",11);
    dns_count(&d,q,60);
    assert(d.queries==1 && d.airplay==1 && d.carplay==1 && !d.invalid);
    q[55]=37;dns_count(&d,q,60);assert(d.invalid==1);
    q[55]=21;q[5]=59;dns_count(&d,q,59);assert(d.invalid==2);
    q[13]=0;dns_count(&d,q,59);assert(d.empty==1);
    q[13]=17;dns_count(&d,q,59);assert(d.limited==1);
    assert(!start_link_due(0,0,1) && !start_link_due(1,2,1));
    assert(start_link_due(5,5,1) && !start_link_due(1804,5,0));
    assert(start_link_due(1805,5,0));
    assert(!start_retry_due(4000,0,1,1,0) && !start_retry_due(500,1,1,1,0));
    assert(start_retry_due(501,1,1,1,0) && !start_retry_due(3000,1,1,0,0));
    assert(start_retry_due(3001,1,1,0,0) && !start_retry_due(4000,1,1,0,1));
    assert(!start_retry_due(4000,1,2,1,0) && !start_retry_due(1,2,1,1,0));
    ip6_addr_t ip;
    char buf[48];
    const char *bad[]={"2001:db8::1","fe81::1","fe80::1%if0","fe80::1::2","fe80:1",
        "fe80:::1","fe80::12345","Fe80::gg","fe80:1:2:3:4:5:6:7:8","fe80:1:2:3:4:5:6:7:",
        "fe80:1111:2222:3333:4444:5555:6666:77777",NULL};
    size_t i;
    assert(ip6addr_aton("fe80::abcd:5",&ip));
    assert(!ip6addr_ntoa_r(&ip,buf,4));
    assert(ip6addr_ntoa_r(&ip,buf,sizeof buf)==buf);
    assert(strcmp(buf,"FE80::ABCD:5")==0);
    printf("synthetic lwIP output %s, endpoint rc=%d\n",buf,cp_wired_endpoint(&w,buf,7000,dummy,"366.0",device));
    fflush(stdout);
    accept(buf,"fe80::abcd:5");
    accept("fe80::1","fe80::1");
    accept("Fe80::AbCd","fe80::abcd");
    accept("FE80:1111:2222:3333:4444:5555:6666:AAAA","fe80:1111:2222:3333:4444:5555:6666:aaaa");
    memset(&w,0,sizeof w);
    for(i=0;i<sizeof bad/sizeof *bad;++i)assert(cp_wired_endpoint(&w,bad[i],7000,dummy,"366.0",device)!=0);
    assert(cp_wired_endpoint(&w,buf,0,dummy,"366.0",device)!=0);
    assert(cp_wired_endpoint(&w,buf,65536,dummy,"366.0",device)!=0);
    assert(cp_wired_endpoint(&w,buf,7000,dummy,"366.0",NULL)!=0);
    assert(cp_wired_endpoint(&w,buf,7000,dummy,"366.0","02:00:00:00:ZZ:01")!=0);
    assert(cp_wired_endpoint(&w,buf,7000,dummy,"366.0","02-00-00-00-AA-01")!=0);
    assert(!w.count && !w.start_length);
    assert(!cp_wired_endpoint(&w,buf,65535,dummy,"366.0",device) && w.start_length && !w.count);
    return 0;
}
