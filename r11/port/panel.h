#include "cp_plist.h"
#include "cp_io.h"
#define KNOB_UID "4d4d4901"
#define SCREEN_UID "b7e6c5a0-1111-4000-8000-000000000001"
struct panel {
 struct cp_knob knob;
 int fd,disabled,layout,exit_requested,remote_off;
 unsigned clicks,steps,homes,backs;
 unsigned soft,short_reads,unknown,duplicates,txfail,last_ack;unsigned seq,acks,other,accepted,rejected,ignored;
 uint64_t due,held,release_at;
};
typedef int (*panel_tx)(void *,const unsigned char *,size_t);
int panel_info(struct cp_plist *);
void panel_close(struct panel *);
void panel_step(struct panel *,uint64_t,int (*)(void),panel_tx,void *);
