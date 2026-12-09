// SPDX-License-Identifier: GPL-3.0-or-later
#include "native-platform.h"
#include "voice-request-shared.h"
#include "request-blob.h"
#include "voice-request-worker.h"
#include "voice-request-startup.h"
#ifdef VR_SMALL
#define VR_VARIANT_ZH "小范围测试版"
#else
#define VR_VARIANT_ZH "完整版"
#endif
static int request_pointer(uint64_t at,uint64_t value){uint64_t actual;return !memio(at,&actual,8,false)&&actual==value;}
static int request_signature(uint64_t at,const uint8_t *want,size_t n){uint8_t actual[64];return n<=sizeof actual&&!memio(at,actual,n,false)&&!memcmp(actual,want,n);}
static int request_blank(uint64_t at,size_t n){for(size_t p=0;p<n;){size_t c=n-p;if(c>0xc00)c=0xc00;if(!zeros(at+p,c))return 0;p+=c;}return 1;}
static uint64_t request_symbol(pid_t pid,const char *symbol){
 const char *libs[]={"libSceLibcInternal.sprx","libc.prx","libSceLibcInternal.prx","libkernel.sprx","libkernel_web.sprx","libkernel_sys.sprx"};
 for(unsigned i=0;i<sizeof libs/sizeof *libs;i++){uint32_t h=0;if(!kernel_dynlib_handle(pid,libs[i],&h)&&h){intptr_t p=kernel_dynlib_dlsym(pid,h,symbol);if(p>0)return (uint64_t)p;}}
 return 0;
}
static int request_restore(uint64_t base,unsigned installed){
 int ok=1;while(installed){const request_site *s=&request_sites[--installed];uint64_t at=base+s->slot,ours=base+VR_CAVE_RVA+s->hook,original=base+s->original;
  if(findgame()!=request_pid)return 0;
  if(request_pointer(at,ours)){if(!put(at,&original,8)||!request_pointer(at,original))ok=0;}else if(!request_pointer(at,original))ok=0;
 }return ok;
}
static int request_run(void){
 request_state=0;request_banks=0;request_bank_count=0;request_sequence=0;request_cursor=0;request_broken=0;
 request_trace_address=0;request_trace_read=0;request_trace_logged=0;request_trace_suppressed=0;
 logmsg("MONITOR_GAME_FOUND pid=%d; 已找到游戏，等待主模块",request_pid);
 uint64_t wait_started=request_ms(),wait_report=0;int warned=0;
 request_module_probe_result probe={0};pid_t observed;
 while((observed=findgame())==request_pid){
  if(request_module_probe(request_pid,&probe))break;
  uint64_t now=request_ms();
  if(!wait_report||now-wait_report>=5000){logmsg("MONITOR_WAIT_MODULE pid=%d elapsed_ms=%llu lookup_rc=%d handle=%u base=%llx memory_ready=%d",request_pid,(unsigned long long)(now-wait_started),probe.lookup_rc,probe.handle,(unsigned long long)probe.mapped,probe.memory_ready);wait_report=now;}
  if(!warned&&now-wait_started>=30000){note("仍在等待游戏主模块，语音替换尚未接入，请查看日志");warned=1;}
  usleep(250000);
 }
 if(observed!=request_pid){logmsg("MONITOR_TARGET_LOST stage=module expected_pid=%d observed_pid=%d elapsed_ms=%llu",request_pid,observed,(unsigned long long)(request_ms()-wait_started));return 0;}
 uint64_t base=(uint64_t)probe.mapped,cave=base+VR_CAVE_RVA;request_state=base+VR_STATE_RVA;
 logmsg("MONITOR_MODULE_READY pid=%d handle=%u base=%llx memory_ready=%d",request_pid,probe.handle,(unsigned long long)base,probe.memory_ready);
 vr_state initial={0};initial.magic=VR_MAGIC;initial.bank_vtable=base+0xa3957b8;
 wait_started=request_ms();wait_report=0;warned=0;
 while((observed=findgame())==request_pid){
  initial.bank_base=0;initial.bank_count=0;
  int base_rc=memio(base+0xdd79e00,&initial.bank_base,8,false),count_rc=memio(base+0xdcfa3d4,&initial.bank_count,4,false);
  if(!base_rc&&!count_rc&&initial.bank_base&&initial.bank_count)break;
  uint64_t now=request_ms();
  if(!wait_report||now-wait_report>=5000){logmsg("MONITOR_WAIT_AUDIO elapsed_ms=%llu bank_read_rc=%d count_read_rc=%d bank_base=%llx bank_count=%u",(unsigned long long)(now-wait_started),base_rc,count_rc,(unsigned long long)initial.bank_base,initial.bank_count);wait_report=now;}
  if(!warned&&now-wait_started>=30000){note("仍在等待游戏音频初始化，语音替换尚未接入，请查看日志");warned=1;}
  usleep(250000);
 }
 if(observed!=request_pid){logmsg("MONITOR_TARGET_LOST stage=audio expected_pid=%d observed_pid=%d elapsed_ms=%llu",request_pid,observed,(unsigned long long)(request_ms()-wait_started));return 0;}
 logmsg("MONITOR_AUDIO_READY bank_base=%llx bank_count=%u elapsed_ms=%llu",(unsigned long long)initial.bank_base,initial.bank_count,(unsigned long long)(request_ms()-wait_started));
 if(initial.bank_count>32767){note("音频资源池结构不匹配，已停止安装");return 1;}
 request_bank_count=initial.bank_count;
 for(unsigned i=0;i<REQUEST_SITE_COUNT;i++){const request_site *s=&request_sites[i];
  if(!request_pointer(base+s->slot,base+s->original)||!request_signature(base+s->original,s->signature,sizeof s->signature)){logmsg("PROFILE_MISMATCH site=%s",s->name);note("游戏版本不匹配，或旧语音插件仍在运行，已停止安装");return 1;}
 }
 bool executable=false;for(size_t at=0;at<sizeof request_blob;at+=4096)if(physical(cave+at,NULL,&executable)==UINT64_MAX||!executable){note("所需代码空间不可用，已停止安装");return 1;}
 if(!request_blank(cave,sizeof request_blob)||!request_blank(request_state,sizeof initial)){note("预留内存已被占用，请重启游戏后再加载语音插件");return 1;}
 initial.mallocfn=request_symbol(request_pid,"malloc");initial.freefn=request_symbol(request_pid,"free");initial.timefn=request_symbol(request_pid,"clock_gettime");if(!initial.timefn)initial.timefn=request_symbol(request_pid,"sceKernelClockGettime");
 if(!initial.mallocfn||!initial.freefn||!initial.timefn){logmsg("SYMBOLS malloc=%llx free=%llx clock=%llx",(unsigned long long)initial.mallocfn,(unsigned long long)initial.freefn,(unsigned long long)initial.timefn);note("无法找到游戏的内存分配或计时函数，已停止安装");return 1;}
 if(!request_source()){note("中文语音资源缺失或校验失败，已停止安装，请检查资源位置");return 1;}
 if(!request_write(cave,request_blob,sizeof request_blob)||!put(request_state,&initial,sizeof initial)){note("初始化失败，语音拦截尚未安装");return 1;}
 unsigned installed=0;uint64_t first=base+VR_CAVE_RVA+request_sites[0].hook;
 // Service callback handles allocations without disk I/O. Install it first.
 if(findgame()!=request_pid||!request_pointer(base+request_sites[0].slot,base+request_sites[0].original))goto failed;
 installed=1;if(!put(base+request_sites[0].slot,&first,8))goto failed;
 // The status hook also services commands while startup has no active voices.
 {uint64_t status_hook=base+VR_CAVE_RVA+request_sites[1].hook;installed=2;
  if(!request_pointer(base+request_sites[1].slot,base+request_sites[1].original)||!put(base+request_sites[1].slot,&status_hook,8))goto failed;}
 uint64_t metadata_bytes=(uint64_t)request_bank_count*sizeof(vr_bank)+(uint64_t)VR_DECODERS*sizeof(vr_decoder)+(uint64_t)VR_TRACE_SLOTS*sizeof(vr_trace),metadata=0;
 logmsg("REQUEST_BOOTSTRAP_WAIT bytes=%llu timeout_ms=120000; 收到回调确认前不启用替换",(unsigned long long)metadata_bytes);
 note("正在等待首次音频回调，请继续进入游戏；显示“接入完成”后再重播测试对白");
 if(request_command_wait(VR_CMD_ALLOC,0,0,0,metadata_bytes,&metadata,120000)!=1||!metadata||!request_zero(metadata,(size_t)metadata_bytes))goto failed;
 request_banks=metadata;uint64_t decoder_table=metadata+(uint64_t)request_bank_count*sizeof(vr_bank);
 request_trace_address=decoder_table+(uint64_t)VR_DECODERS*sizeof(vr_decoder);request_image_base=base;request_pool=initial.bank_base;
 if(!put(request_state+offsetof(vr_state,traces),&request_trace_address,8))goto failed;
 if(!put(request_state+offsetof(vr_state,banks),&metadata,8)||!put(request_state+offsetof(vr_state,decoders),&decoder_table,8))goto failed;
 for(unsigned i=2;i<REQUEST_SITE_COUNT;i++){
  const request_site *s=&request_sites[i];uint64_t hook=base+VR_CAVE_RVA+s->hook;
  if(findgame()!=request_pid||!request_pointer(base+s->slot,base+s->original))goto failed;
  installed=i+1; // Include a partially written pointer in rollback verification.
  if(!put(base+s->slot,&hook,8))goto failed;
 }
 {uint32_t enabled=1;if(!put(request_state+offsetof(vr_state,enabled),&enabled,4))goto failed;}
 logmsg("REQUEST_HOOKS_READY variant=" VR_VARIANT " pid=%d base=%llx banks=%u metadata=%llu; 资源上传完成后放行，缓存跟随资源及解码器生命周期",request_pid,(unsigned long long)base,request_bank_count,(unsigned long long)metadata_bytes);
 note(VR_VARIANT_ZH "：语音拦截接入完成，请重播测试对白。实际中文命中请查看日志。");
 uint64_t last_report=0;
 while(findgame()==request_pid&&!request_broken){
  // Prefer known replacement selectors, with one oldest-any turn for fairness.
  for(unsigned i=0;i<4&&!request_broken;i++){uint32_t slot;vr_bank b;if(!request_next_pending(i<3,&slot,&b))break;request_one(slot,&b);}
  request_drain_trace();
  uint64_t now=request_ms();if(now-last_report>=1000){vr_state s;if(!memio(request_state,&s,sizeof s,false))logmsg("REQUEST_STATS status=%llu held=%llu published=%llu binds=%llu matches=%llu misses=%llu original_sticky=%llu live_bytes=%llu peak_bytes=%llu allocated=%llu freed=%llu timeout=%llu stale=%llu decoder_overflow=%llu retire_deferred=%llu",(unsigned long long)s.status_calls,(unsigned long long)s.held,(unsigned long long)s.published,(unsigned long long)s.bind_calls,(unsigned long long)s.matches,(unsigned long long)s.misses,(unsigned long long)s.sticky_original,(unsigned long long)s.live_bytes,(unsigned long long)s.peak_bytes,(unsigned long long)s.allocations,(unsigned long long)s.frees,(unsigned long long)s.timeouts,(unsigned long long)s.stale,(unsigned long long)s.decoder_overflow,(unsigned long long)s.retire_deferred);last_report=now;}
  {static uint64_t report_at=0;uint64_t now=request_ms();if(now-report_at>=5000){vr_state s;if(!memio(request_state,&s,sizeof s,false))logmsg("REQUEST_DISCOVERY checked=%llu registered=%llu trace_dropped=%llu trace_logged=%llu trace_suppressed=%llu",(unsigned long long)s.discovery_checks,(unsigned long long)s.discovery_registered,(unsigned long long)s.trace_dropped,(unsigned long long)request_trace_logged,(unsigned long long)request_trace_suppressed);report_at=now;}}
  request_log_tick();
  usleep(2000);
 }
 // Hooks remain valid in game memory if the worker exits. Pending gates expire;
 // already chosen Chinese buffers stay pinned until their decoder releases them.
 logmsg("REQUEST_WORKER_END game_alive=%d broken=%d",findgame()==request_pid,request_broken);return request_broken?1:0;
failed:
 {uint32_t off=0;if(findgame()==request_pid)put(request_state+offsetof(vr_state,enabled),&off,4);int restored=request_restore(base,installed);note(restored?"语音加载器安装失败，已恢复原回调，请重启游戏后重试":"安装失败且无法确认回调已恢复，请重启主机");}
 return 1;
}
int main(void){
 signal(SIGPIPE,SIG_IGN);mkdir(ROOT,0777);logfile=fopen(ROOT "/voice-request-" VR_VARIANT ".log","a");if(!logfile)return 1;
 static char log_buffer[32768];setvbuf(logfile,log_buffer,_IOFBF,sizeof log_buffer);
 int lock=socket(AF_INET,SOCK_DGRAM,0);struct sockaddr_in addr={0};addr.sin_family=AF_INET;addr.sin_port=htons(47993);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(lock<0||bind(lock,(struct sockaddr*)&addr,sizeof addr)){note("已有语音插件正在运行，切换版本前请重启主机");return 1;}
 uint32_t fw=kernel_get_fw_version()>>16;logmsg("v" VR_VERSION " REQUEST_LOAD_MONITOR variant=" VR_VARIANT " fw=%04x; 补充登记已加载资源；保持整句语言选择；中文诊断",fw);
 if((fw&0xff00)!=0x1300){note("此版本需要 13.x 系统，已停止安装");return 1;}
 note(VR_VARIANT_ZH "：监测器已启动，请进入游戏；此时语音替换尚未接入。");
 for(;;){
  logmsg("MONITOR_WAIT_GAME PPSA38500");while((request_pid=findgame())<0)usleep(250000);
  int result=request_run();logmsg("MONITOR_SESSION_END pid=%d result=%d",request_pid,result);fflush(logfile);
  // Never reinstall into the same process after an error or worker failure.
  while(findgame()==request_pid)usleep(250000);
#ifndef VR_SMALL
  if(request_pack){fclose(request_pack);request_pack=NULL;}
#endif
  free(request_index);free(request_candidates);free(request_marks);request_index=NULL;request_candidates=NULL;request_marks=NULL;request_count=0;
 }
}
