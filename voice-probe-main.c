// SPDX-License-Identifier: GPL-3.0-or-later
// Process lookup/page walking adapted from VI-Patch (local pinned source).
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <netinet/in.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "voice-probe-shared.h"
#include "probe-blob.h"
#ifdef VP_ABC_DEBUG
#include "abc-samples.h"
#endif
#define ROOT "/data/gta-voice"
typedef struct {char pad[45];char msg[3075];} notification;
int sceKernelSendNotificationRequest(int,notification*,size_t,int);
int sceKernelGetAppInfo(pid_t,void*);
static FILE *logfile,*events;
static uint64_t dmap,cr3;
static void logmsg(const char *fmt,...){char b[1024];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);if(logfile){fprintf(logfile,"%lld %s\n",(long long)time(NULL),b);fflush(logfile);}klog_printf("[voice-probe] %s\n",b);}
static void note(const char *text){notification n={0};snprintf(n.msg,sizeof n.msg,"Voice probe: %s\n-- 米小刁",text);logmsg("NOTE %s",text);sceKernelSendNotificationRequest(0,&n,sizeof n,0);}
static pid_t findgame(void){
 int mib[4]={CTL_KERN,KERN_PROC,KERN_PROC_PROC,0};size_t n=0;
 if(sysctl(mib,4,NULL,&n,NULL,0)||!n)return -1;
 n+=n/2;uint8_t *buf=malloc(n);if(!buf)return -1;
 if(sysctl(mib,4,buf,&n,NULL,0)){free(buf);return -1;}
 pid_t pid=-1;
 for(size_t p=0;p+sizeof(struct kinfo_proc)<=n;){struct kinfo_proc *k=(void*)(buf+p);if(k->ki_structsize<(int)sizeof(*k)||(size_t)k->ki_structsize>n-p)break;p+=k->ki_structsize;if(k->ki_pid<=0||strncmp(k->ki_comm,"eboot.bin",9))continue;
  uint8_t info[256]={0};if(sceKernelGetAppInfo(k->ki_pid,info))continue;
  for(size_t i=0;i+10<=sizeof info;i++)if(!memcmp(info+i,"PPSA38500",10)){pid=k->ki_pid;break;}
  if(pid>0)break;
 }free(buf);return pid;
}
static bool memory_init(pid_t pid){intptr_t proc=kernel_get_proc(pid);if(!proc||!KERNEL_OFFSET_VMSPACE_VM_PMAP)return false;uint64_t vm=kernel_getlong(proc+KERNEL_OFFSET_PROC_P_VMSPACE),d[2];if(!vm||kernel_copyout((intptr_t)(vm+KERNEL_OFFSET_VMSPACE_VM_PMAP+32),d,sizeof d))return false;dmap=d[0]-d[1];cr3=d[1];return cr3&&dmap;}
static uint64_t physical(uint64_t va,uint64_t *limit,bool *executable){uint64_t e=cr3&0x000ffffffffff000ull;bool nx=false;for(int sh=39;sh>=12;sh-=9){e=(uint64_t)kernel_getlong((intptr_t)(dmap+e+((va>>sh)&511)*8));if(!(e&1))return UINT64_MAX;nx|=!!(e&(1ull<<63));if((e&128)||sh==12){e&=(1ull<<52)-(1ull<<sh);e|=va&((1ull<<sh)-1);if(limit)*limit=(e|((1ull<<sh)-1))+1;if(executable)*executable=!nx;return e;}e&=0x000ffffffffff000ull;}return UINT64_MAX;}
static int memio(uint64_t va,void *buf,size_t n,bool write){if(!va||va>=0x800000000000ull||n>0x800000000000ull-va)return -1;uint8_t *p=buf;while(n){uint64_t lim,pa=physical(va,&lim,NULL);if(pa==UINT64_MAX||lim<=pa)return -1;size_t c=lim-pa;if(c>n)c=n;int rc=write?kernel_copyin(p,(intptr_t)(dmap+pa),c):kernel_copyout((intptr_t)(dmap+pa),p,c);if(rc)return -1;p+=c;va+=c;n-=c;}return 0;}
static bool put(uint64_t va,const void *b,size_t n){uint8_t check[0xc00];if(n>sizeof check)return false;return !memio(va,(void*)b,n,true)&&!memio(va,check,n,false)&&!memcmp(check,b,n);}
static bool zeros(uint64_t va,size_t n){uint8_t b[0xc00];if(n>sizeof b||memio(va,b,n,false))return false;for(size_t i=0;i<n;i++)if(b[i])return false;return true;}
static void hex(FILE *f,const uint8_t *b,size_t n){for(size_t i=0;i<n;i++)fprintf(f,"%02x",b[i]);}
static uint32_t u32(const uint8_t *b){uint32_t x;memcpy(&x,b,4);return x;}
static uint16_t u16(const uint8_t *b){uint16_t x;memcpy(&x,b,2);return x;}
static uint64_t u64(const uint8_t *b){uint64_t x;memcpy(&x,b,8);return x;}
#ifdef VP_LIVE_VOICE
#include "voice-live-loader.h"
#endif
#ifdef VP_MAP_PROBE
#include "voice-map-capture.h"
#endif
int main(void){
 signal(SIGPIPE,SIG_IGN);mkdir(ROOT,0777);
 int lock=socket(AF_INET,SOCK_DGRAM,0);struct sockaddr_in sa={0};sa.sin_family=AF_INET;sa.sin_port=htons(47993);sa.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(lock<0||bind(lock,(struct sockaddr*)&sa,sizeof sa)){note("already running");return 1;}
 logfile=fopen(ROOT "/voice-probe.log","a");
 uint32_t fw=kernel_get_fw_version()>>16;
#ifdef VP_LIVE_VOICE
 logmsg("v0.5.6 GAME_AUDIO_LIVE_TEST fw=%04x; direct verified active decoder refresh",fw);
#elif defined(VP_MAP_PROBE)
 logmsg("v0.4 GAME_AUDIO_RESOURCE_MAP fw=%04x; original audio; AWC header capture",fw);
#elif defined(VP_ABC_DEBUG)
 logmsg("v0.3.1 GAME_AUDIO_ABC_DEBUG fw=%04x; spoken ABC, 15 seconds after upload",fw);
#elif defined(VP_TONE_DEBUG)
 logmsg("v0.2 GAME_AUDIO_TONE_DEBUG fw=%04x; test pulses on all decoded sources for first 15 seconds",fw);
#else
 logmsg("v0.2 GAME_AUDIO_OBSERVER fw=%04x; original audio only",fw);
#endif
 if((fw&0xff00)!=0x1300){note("13.x firmware required; no writes");return 1;}
 pid_t pid=findgame();if(pid<0){note("start GTA6, enter gameplay, then load this ELF");return 1;}
 uint32_t handle;if(kernel_dynlib_handle(pid,"eboot.bin",&handle)){note("game module unavailable");return 1;}
 intptr_t mapped=kernel_dynlib_mapbase_addr(pid,handle);if(mapped<=0||!memory_init(pid)){note("game memory unavailable");return 1;}
 uint64_t base=(uint64_t)mapped,slot=0,original=base+VP_ORIGINAL_RVA,cave=base+VP_CAVE_RVA,state=base+VP_STATE_RVA;
 logmsg("pid=%d base=%llx vtable=%llx original=%llx",pid,(unsigned long long)base,(unsigned long long)(base+VP_VTABLE_RVA),(unsigned long long)original);
 uint8_t code[sizeof original_signature];bool executable=false;
 if(memio(original,code,sizeof code,false)||memcmp(code,original_signature,sizeof code)||memio(base+VP_VTABLE_RVA,&slot,8,false)||slot!=original){logmsg("Profile mismatch slot=%llx expected=%llx",(unsigned long long)slot,(unsigned long long)original);note("audio entry differs or already hooked; no writes");return 1;}
 if(physical(cave,NULL,&executable)==UINT64_MAX||!executable||!zeros(cave,sizeof probe_blob)||!zeros(state,sizeof(vp_state))){note("probe space occupied or unavailable; no writes");return 1;}
 events=fopen(ROOT "/voice-probe.jsonl","a");if(!events||!logfile){note("cannot open capture files; no writes");return 1;}
#ifdef VP_MAP_PROBE
 mapfile=fopen(ROOT "/voice-map.jsonl","a");if(!mapfile){note("cannot open resource map; no writes");return 1;}
 fprintf(mapfile,"{\"session\":%lld,\"version\":\"0.4\",\"pid\":%d,\"base\":\"%llx\"}\n",(long long)time(NULL),pid,(unsigned long long)base);fflush(mapfile);
#endif
 fprintf(events,"{\"session\":%lld,\"pid\":%d,\"base\":\"%llx\",\"mode\":\"pre_frame_observation\"}\n",(long long)time(NULL),pid,(unsigned long long)base);fflush(events);
 static vp_state init;vp_initialize(&init);
#ifdef VP_LIVE_VOICE
 if(!live_source()){note("GTA6_Voice index/RPF missing or invalid; no writes");return 1;}
  live_pid=pid;
#endif
#if defined(VP_ABC_DEBUG) || defined(VP_LIVE_VOICE)
 const char *libs[]={"libSceLibcInternal.sprx","libc.prx","libSceLibcInternal.prx"};
 for(unsigned i=0;i<3&&!init.mallocfn;i++){uint32_t h=0;if(!kernel_dynlib_handle(pid,libs[i],&h)&&h){intptr_t fn=kernel_dynlib_dlsym(pid,h,"malloc");if(fn>0)init.mallocfn=(uint64_t)fn;}}
 if(!init.mallocfn){note("game allocator unavailable; no writes");return 1;}
#ifdef VP_ABC_DEBUG
 init.sample_count=sizeof abc_samples/4;
#endif
#endif
 logmsg("Initial state: enabled=%u test_audio_enabled=%u",init.enabled,init.tone_enabled);
#ifdef VP_LIVE_VOICE
 logmsg("VOICE allocator=%llx requested_sizes=16777216,4194304,1048576",(unsigned long long)init.mallocfn);
#endif
 if(!put(cave,probe_blob,sizeof probe_blob)||!put(state,&init,sizeof init)){note("probe initialization failed; vtable unchanged");return 1;}
 if(findgame()!=pid||memio(base+VP_VTABLE_RVA,&slot,8,false)||slot!=original){note("game or callback changed before install; stopped");return 1;}
 if(!put(base+VP_VTABLE_RVA,&cave,8)){
  bool restored=false;
  if(findgame()==pid){
   uint32_t magic=0,off=0;
   if(!memio(state,&magic,4,false)&&magic==VP_MAGIC)put(state+offsetof(vp_state,enabled),&off,4);
   if(!memio(base+VP_VTABLE_RVA,&slot,8,false))restored=slot==original||(slot==cave&&put(base+VP_VTABLE_RVA,&original,8));
  }
  note(restored?"install failed; original pointer restored":"install failure; restart console");return 1;
 }
#ifdef VP_LIVE_VOICE
 note("matching voice resources for 10 minutes; misses keep original audio");
#elif defined(VP_ABC_DEBUG)
 note("preparing spoken ABC; keep the game running");
#elif defined(VP_TONE_DEBUG)
 note("test beeps for 15 seconds; capturing 90 seconds. Play dialogue.");
#else
 note("capturing 90 seconds; play dialogue. Original audio remains.");
#endif
 uint32_t consumed=0,records=0;bool alive=true;vp_state header;
 struct timespec started,now;clock_gettime(CLOCK_MONOTONIC,&started);
#ifdef VP_ABC_DEBUG
 long speech_started=-1;
#endif
 for(;;){
  if(findgame()!=pid){alive=false;logmsg("Game exited; stop capture");break;}
  clock_gettime(CLOCK_MONOTONIC,&now);
#ifdef VP_LIVE_VOICE
  if(now.tv_sec-started.tv_sec>=600)break;
#else
  if(now.tv_sec-started.tv_sec>=90)break;
#endif
  if(memio(state,&header,32,false)||header.magic!=VP_MAGIC){logmsg("State unavailable or changed");break;}
#ifdef VP_LIVE_VOICE
  if(!live_arena){uint64_t arena=0;
   if(memio(state+offsetof(vp_state,speech),&arena,8,false)){logmsg("VOICE allocation unreadable");break;}
   if(arena){
    uint32_t capacity=0;
    if(memio(state+offsetof(vp_state,alloc_bytes),&capacity,4,false)||capacity<VL_PCM_START||capacity>VL_BYTES){logmsg("VOICE invalid allocation capacity");break;}
    live_capacity=capacity;
    vl_control ctl={0};ctl.magic=VL_MAGIC;uint32_t ready=1;int initialized=1;
    for(size_t at=0;at<sizeof ctl;){size_t n=sizeof ctl-at;if(n>0xc00)n=0xc00;if(!put(arena+at,(uint8_t*)&ctl+at,n)){initialized=0;break;}at+=n;}
    if(!initialized||!put(state+offsetof(vp_state,speech_ready),&ready,4)){logmsg("VOICE control initialization failed");break;}
    live_arena=arena;logmsg("VOICE arena ready; bytes=%u",live_capacity);
   }else if(now.tv_sec-started.tv_sec>30){
    vp_state diag;
    if(!memio(state,&diag,sizeof diag,false))logmsg("VOICE allocation timeout: live_calls=%u attempts=%u status=%u bytes=%u lock=%u enabled=%u audio_enabled=%u malloc=%llx speech=%llx",diag.live_calls,diag.alloc_attempts,diag.alloc_status,diag.alloc_bytes,diag.alloc_lock,diag.enabled,diag.tone_enabled,(unsigned long long)diag.mallocfn,(unsigned long long)diag.speech);
    else logmsg("VOICE allocation timeout; diagnostics unreadable");
    break;
   }
  }
#endif
#ifdef VP_TONE_DEBUG
#ifdef VP_ABC_DEBUG
  if(speech_started<0){uint64_t speech=0;
   if(memio(state+offsetof(vp_state,speech),&speech,8,false)){logmsg("Cannot read speech allocation");break;}
   if(speech){bool ok=true;
    for(size_t off=0;off<sizeof abc_samples;){size_t n=sizeof abc_samples-off;if(n>0xc00)n=0xc00;
     if(findgame()!=pid||!put(speech+off,abc_samples+off,n)){ok=false;break;}off+=n;
    }
    uint32_t ready=1;
    if(!ok||!put(state+offsetof(vp_state,speech_ready),&ready,4)){logmsg("ABC upload failed; stopping");break;}
    clock_gettime(CLOCK_MONOTONIC,&now);speech_started=now.tv_sec;
    logmsg("ABC ready: samples=%u bytes=%zu buffer=%llx",init.sample_count,sizeof abc_samples,(unsigned long long)speech);
    note("spoken A B C for 15 seconds; capture continues to 90 seconds");
   }else if(now.tv_sec-started.tv_sec>30){logmsg("Game allocator did not provide speech memory");break;}
  }
  if(init.tone_enabled&&speech_started>=0&&now.tv_sec-speech_started>=15){uint32_t off=0;
#else
  if(init.tone_enabled&&now.tv_sec-started.tv_sec>=15){uint32_t off=0;
#endif
   if(!put(state+offsetof(vp_state,tone_enabled),&off,4)){logmsg("Cannot stop tone; ending capture");break;}
   init.tone_enabled=0;note("test audio ended; observing original audio until 90 seconds");
  }
#endif
#ifdef VP_LIVE_VOICE
  live_progress();
  live_refresh_bindings(base,capture_binding);
#endif
  uint32_t available=header.write-consumed;if(available>VP_SLOTS){logmsg("Invalid queue distance; stopping");break;}
  for(uint32_t i=0;i<available;i++){
   vp_record rec;uint64_t at=state+offsetof(vp_state,records)+(consumed&(VP_SLOTS-1))*sizeof rec;
   if(memio(at,&rec,sizeof rec,false)||rec.sequence!=consumed+1)break;
#ifdef VP_MAP_PROBE
   capture_binding(base,&rec);
#endif
   uint64_t decoder=u64(rec.snapshot+0x60);uint8_t dec[256]={0};bool decoded=decoder&&decoder<0x800000000000ull&&!memio(decoder,dec,sizeof dec,false);
   fprintf(events,"{\"time\":%lld,\"seq\":%u,\"call\":%u,\"object\":\"%llx\",\"sound_id\":%u,\"channels\":%u,\"decoder\":\"%llx\",\"flags\":%u,\"object_hex\":\"",(long long)time(NULL),rec.sequence,rec.call,(unsigned long long)rec.object,u16(rec.snapshot+0x34),u16(rec.snapshot+0x78),(unsigned long long)decoder,u32(rec.snapshot+0x114));hex(events,rec.snapshot,sizeof rec.snapshot);fprintf(events,"\",\"decoder_read\":%s,\"decoder_hex\":\"",decoded?"true":"false");if(decoded)hex(events,dec,sizeof dec);fprintf(events,"\"}\n");consumed++;records++;
  }
  fflush(events);
#ifdef VP_MAP_PROBE
  fflush(mapfile);
#endif
  if(!put(state+offsetof(vp_state,read),&consumed,4)){logmsg("Queue acknowledgement failed");break;}
  usleep(50000);
 }
 if(alive&&findgame()==pid){uint32_t off=0;
#ifdef VP_LIVE_VOICE
  if(live_arena){vl_control ctl;if(!memio(live_arena,&ctl,sizeof ctl,false)&&ctl.magic==VL_MAGIC)for(uint32_t i=0;i<live_used;i++)logmsg("VOICE OUTPUT slot=%u written_blocks=%u ended=%u",i,ctl.slots[i].hits,ctl.slots[i].ended);}
#endif
  if(!memio(state,&header,32,false)&&header.magic==VP_MAGIC){put(state+offsetof(vp_state,enabled),&off,4);uint32_t hits=0;memio(state+offsetof(vp_state,tone_hits),&hits,4,false);logmsg("calls=%u records=%u dropped=%u tone_hits=%u",header.calls,records,header.dropped,hits);}
  else logmsg("State ownership lost; leaving state untouched");
  if(!memio(base+VP_VTABLE_RVA,&slot,8,false)&&slot==cave&&put(base+VP_VTABLE_RVA,&original,8))note("capture complete; original audio callback restored");
  else note("capture stopped; restart game before another test");
 }
#ifdef VP_MAP_PROBE
 logmsg("MAP stable_headers=%u failed_reads=%u",map_ok,map_failed);fclose(mapfile);
#endif
#ifdef VP_LIVE_VOICE
 live_last_report();
 logmsg("VOICE SUMMARY matched=%u decoded=%u uploaded=%u failed=%u handoffs=%u",live_matches,live_decoded,live_uploaded,live_failures,live_handoffs);if(live_rpf)fclose(live_rpf);free(live_index);
#endif
 logmsg("END records=%u; callback code/state retained until game exits",records);fclose(events);fclose(logfile);close(lock);return 0;
}
