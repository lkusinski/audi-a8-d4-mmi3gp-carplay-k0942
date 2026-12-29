from pathlib import Path
s=Path('tree/r11/port/oem_player.c').read_text()
a='''#define _GNU_SOURCE
#include <assert.h>
#include <sys/types.h>
'''+s[s.index('#include <sys/mman.h>'):s.index('static int read_movie')].replace('#include <devctl.h>','')+'''
static pid_t spawn(const char *path,int n,int *map,void *unused,char **args,char **env){
 posix_spawn_file_actions_t fa;pid_t child;
 assert(!posix_spawn_file_actions_init(&fa));
 for(int i=0;i<n;i++)assert(!posix_spawn_file_actions_adddup2(&fa,map[i],i));
 int rc=posix_spawn(&child,path,&fa,NULL,args,env);posix_spawn_file_actions_destroy(&fa);return rc?-1:child;
}
static void serve(struct player *p){
 assert(p->published==1&&p->slots[0][4]==0x65);
 p->consumed=1;p->position=123;
 while(!p->stop&&getppid()==p->owner)delay_ms(1);
 _exit(0);
}
'''+s[s.index('static const char *image_path;'):]+r'''
int main(int argc,char **argv){
 if(argc==2)return player_worker(!strcmp(argv[1],"--media-probe"));
 player_set_path("/not-a-file");assert(player_probe());
 player_set_path(argv[0]);for(int i=0;i<10;i++)assert(!player_probe());
 unsigned char cfg[]={0,0,0,1,103,66,0,30,0,0,0,1,104,1},frame[]={0,0,0,1,101,2};
 for(int k=0;k<10;k++){
 struct player *p=player_start(cfg,sizeof cfg,frame,sizeof frame);assert(p);
 unsigned ms=0,slots=0;
 for(int j=0;j<300&&!ms;j++){delay_ms(2);assert(!player_status(p,&ms,&slots));}
 assert(ms==123&&slots==1&&p->ready);
 for(int j=0;j<RING;j++)assert(!player_push(p,frame,sizeof frame));
 assert(player_push(p,frame,sizeof frame));player_stop(p);
 }
 assert(waitpid(-1,NULL,WNOHANG)==-1&&errno==ECHILD);puts("IPC PASS");
}
'''
Path('ipc.c').write_text(a)
