// Payload-side pack I/O. The game hooks only publish/request memory operations.
#include "voice-full-pack.h"
#include "voice-user-config.h"
#include "voice-category-filter.h"
static int request_source_error;
#include "voice-awc-layout.h"
#ifdef VR_SMALL
#include "voice-scene-shared.h"
#include "scene-data.h"
#endif
static vf_entry *request_index;
static uint32_t request_format=1;
static uint32_t request_count,*request_candidates;
static uint8_t *request_marks;
#ifndef VR_SMALL
static FILE *request_pack;
#endif
static uint64_t request_state,request_banks;
static uint32_t request_bank_count,request_sequence,request_cursor;
static pid_t request_pid;
static int request_broken;
static uint64_t request_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static int request_compare(const void *a,const void *b){const vf_entry *x=a,*y=b;return x->stream<y->stream?-1:x->stream>y->stream;}
static int request_source(void){
 request_source_error=0;
#ifdef VR_SMALL
 if(request_enabled!=7){request_source_error=1;return 0;}
 request_count=NS_ENTRY_COUNT;request_index=calloc(request_count,sizeof *request_index);if(!request_index)return 0;
 for(uint32_t i=0;i<request_count;i++){const ni_entry *s=&scene_entries[i];vf_entry *e=&request_index[i];
  e->old_data=s->old_data;e->old_seek=s->old_seek;e->new_data=s->new_data;e->new_seek=s->new_seek;
  e->old_bytes=s->old_bytes;e->old_seek_bytes=s->old_seek_bytes;e->new_bytes=s->new_bytes;e->new_seek_bytes=s->new_seek_bytes;e->stream=s->stream;e->samples=s->samples;
  e->hash=vf_hash(native_payload+e->old_data,e->old_bytes);e->new_hash=vf_hash(native_payload+e->new_data,e->new_bytes);e->reserved=vf_hash(native_payload+e->new_seek,e->new_seek_bytes);
 }logmsg("REQUEST_SOURCE 内置场景资源 entries=%u",request_count);
#else
 const char *inside[]={"/data/gta-voice/voice-full.pack","/data/gta-voice/GTA6_Voice/pack/story000/voice-full.pack","/data/gta-voice/pack/story000/voice-full.pack"};char path[256];
 for(unsigned i=0;i<11;i++){
  if(i<8)snprintf(path,sizeof path,"/mnt/usb%u/GTA6_Voice/pack/story000/voice-full.pack",i);else snprintf(path,sizeof path,"%s",inside[i-8]);
  FILE *f=fopen(path,"rb");if(!f)continue;vf_header h;int ok=fread(&h,1,sizeof h,f)==sizeof h&&!fseeko(f,0,SEEK_END);int64_t bytes=ok?ftello(f):-1;
  if(!ok||bytes<0||vf_check_header(&h,(uint64_t)bytes)){fclose(f);continue;}
  vf_entry *es=malloc((size_t)h.count*sizeof *es);if(!es){fclose(f);return 0;}
  if(fseeko(f,(int64_t)h.index_offset,SEEK_SET)||fread(es,sizeof *es,h.count,f)!=h.count||vf_check_index(&h,es)){free(es);fclose(f);continue;}
  uint32_t filtered=0;
  if(!vc_load(path,&h,es,request_enabled,&filtered)){free(es);fclose(f);request_source_error=1;return 0;}
  if(!filtered){free(es);fclose(f);request_source_error=2;return 0;}
  request_pack=f;request_index=es;request_count=filtered;request_format=h.version;logmsg("REQUEST_SOURCE path=%s format=%u entries=%u bytes=%llu",path,h.version,h.count,(unsigned long long)h.file_bytes);break;
 }
 if(!request_pack)return 0;
#endif
 qsort(request_index,request_count,sizeof *request_index,request_compare);
 request_candidates=malloc((size_t)request_count*sizeof *request_candidates);request_marks=calloc(request_count,1);return request_candidates&&request_marks;
}
static int request_read(uint64_t at,uint8_t *to,uint32_t n){
#ifdef VR_SMALL
 if(at>sizeof native_payload||n>sizeof native_payload-at)return 0;memcpy(to,native_payload+at,n);return 1;
#else
 return !fseeko(request_pack,(int64_t)at,SEEK_SET)&&fread(to,1,n,request_pack)==n;
#endif
}
static int request_write(uint64_t p,const void *data,size_t bytes){const uint8_t *b=data;for(size_t at=0;at<bytes;){size_t n=bytes-at;if(n>0xc00)n=0xc00;if(findgame()!=request_pid||!put(p+at,b+at,n))return 0;at+=n;}return 1;}
static int request_zero(uint64_t p,size_t bytes){const uint8_t zero[0xc00]={0};for(size_t at=0;at<bytes;){size_t n=bytes-at;if(n>sizeof zero)n=sizeof zero;if(findgame()!=request_pid||!put(p+at,zero,n))return 0;at+=n;}return 1;}
static void request_command_status(const char *reason,uint32_t op,uint64_t started){
 vr_state view={0};int rc=memio(request_state,&view,sizeof view,false);
 logmsg("REQUEST_COMMAND_STATE reason=%s op=%u elapsed_ms=%llu read_rc=%d magic=%08x seq=%u done=%u result=%u lock=%u frame=%llu service=%llu status=%llu output=%llx",reason,op,(unsigned long long)(request_ms()-started),rc,view.magic,view.command_sequence,view.command_done,view.command_result,view.service_lock,(unsigned long long)view.frame_calls,(unsigned long long)view.service_calls,(unsigned long long)view.status_calls,(unsigned long long)view.command_output);
}
static int request_command_wait(uint32_t op,uint32_t slot,uint32_t generation,uint64_t ptr,uint64_t bytes,uint64_t *output,uint64_t wait_ms){
 uint64_t started=request_ms(),last_report=started;const char *reason="publish_failed";
 if(request_broken)return -1;vr_state fields={0};fields.command=op;fields.command_slot=slot;fields.command_generation=generation;fields.command_pointer=ptr;fields.command_bytes=bytes;
 // Publish the sequence last. Never overwrite an unacknowledged command.
 if(!put(request_state+offsetof(vr_state,command),&fields.command,4)||
    !request_write(request_state+offsetof(vr_state,command_slot),&fields.command_slot,offsetof(vr_state,nodes)-offsetof(vr_state,command_slot)))goto broken;
 uint32_t seq=++request_sequence;if(!put(request_state+offsetof(vr_state,command_sequence),&seq,4))goto broken;
 uint64_t until=request_ms()+wait_ms;while(request_ms()<until){
  uint32_t done=0;
  if(findgame()!=request_pid){reason="target_lost";goto broken;}
  if(memio(request_state+offsetof(vr_state,command_done),&done,4,false)){reason="ack_read_failed";goto broken;}
  if(done==seq){uint32_t result;if(memio(request_state+offsetof(vr_state,command_result),&result,4,false))goto broken;
   if(output&&memio(request_state+offsetof(vr_state,command_output),output,8,false))goto broken;
   if(wait_ms>5000)request_command_status("startup_ack",op,started);
   return result?1:0;
  }
  uint64_t now=request_ms();if(now-last_report>=5000){request_command_status("waiting",op,started);last_report=now;}
  usleep(wait_ms>5000?20000:2000);
 }
 reason="timeout";
broken:request_broken=1;
 if(findgame()==request_pid)request_command_status(reason,op,started);
 logmsg("REQUEST_WORKER_STOP 命令确认状态不确定 op=%u reason=%s；已停止发送新命令",op,reason);return -1;
}
static int request_command(uint32_t op,uint32_t slot,uint32_t generation,uint64_t ptr,uint64_t bytes,uint64_t *output){
 return request_command_wait(op,slot,generation,ptr,bytes,output,5000);
}
static void request_collect(uint32_t stream,uint32_t *n){
 uint32_t lo=0,hi=request_count;while(lo<hi){uint32_t m=lo+(hi-lo)/2;if(request_index[m].stream<stream)lo=m+1;else hi=m;}
 for(uint32_t i=lo;i<request_count&&request_index[i].stream==stream;i++)if(!request_marks[i]){request_marks[i]=1;request_candidates[(*n)++]=i;}
}
static int request_snapshot(uint32_t slot,vr_bank *b){
 vr_bank other;uint64_t p=request_banks+(uint64_t)slot*sizeof *b;
 return !memio(p,b,sizeof *b,false)&&!b->lock&&b->stage==VR_WAIT&&!memio(p,&other,sizeof other,false)&&!memcmp(b,&other,sizeof *b);
}
static int request_is_same(uint32_t slot,const vr_bank *b){vr_bank now;return request_snapshot(slot,&now)&&now.generation==b->generation&&now.header==b->header&&now.resource==b->resource&&now.selector==b->selector;}
static uint64_t request_trace_address,request_trace_read,request_trace_logged,request_trace_suppressed,request_image_base,request_pool;
static const char *request_reason(uint32_t r){
 static const char *names[]={"已替换","原声字节数不同","索引长度不同","采样数不同","起播范围不同","循环参数不同","偏移不为零","数据指针为空","原声音频内容不同","原声索引内容不同","音频格式不适用","解码器登记失败","尚无已发布候选","保持此前原声选择"};
 return r<sizeof names/sizeof *names?names[r]:"未知";
}
static void request_drain_trace(void){
 if(!request_trace_address)return;
 uint64_t written=0;if(memio(request_state+offsetof(vr_state,trace_write),&written,8,false))return;
 if(written<request_trace_read||written-request_trace_read>VR_TRACE_SLOTS)return;
 // Bound diagnostic work per pass so audio preparation gets another turn.
 if(written-request_trace_read>64)written=request_trace_read+64;
 while(request_trace_read<written){
  vr_trace batch[16];uint64_t ring=request_trace_read&(VR_TRACE_SLOTS-1),count=written-request_trace_read;
  if(count>16)count=16;if(count>VR_TRACE_SLOTS-ring)count=VR_TRACE_SLOTS-ring;
  if(memio(request_trace_address+ring*sizeof(vr_trace),batch,(size_t)count*sizeof(vr_trace),false))return;
  for(uint64_t i=0;i<count;i++){
   vr_trace t=batch[i];if(t.sequence!=request_trace_read+1)return;
   if(request_trace_logged<VR_TRACE_LOG_LIMIT){
    uint64_t vt=0;int bank_rc=-1;
    if(t.input.bank<request_bank_count)bank_rc=memio(request_pool+(uint64_t)t.input.bank*0x870,&vt,8,false);
   logmsg("REQUEST_BIND_TRACE seq=%llu bank=%u stage=%u generation=%u resource=%u node=%llx choice=%u matched=%u bytes=%u seek_bytes=%u samples=%u end=%u start=%u offset=%u codec=%u channels=%u rate=%u decoder=%llx data=%llx seek=%llx bank_read_rc=%d vtable_rva=%llx reason=%u reason_text=%s candidate_stream=%08x checked=%u loop=%u frame=%llu resource_selector=%08x",(unsigned long long)t.sequence,t.input.bank,t.stage,t.generation,t.resource,(unsigned long long)t.node,t.choice,t.matched,t.input.bytes,t.input.seek_bytes,t.input.count,t.input.end,t.input.start,t.input.offset,t.codec,t.channels,t.rate,(unsigned long long)t.decoder,(unsigned long long)t.input.data,(unsigned long long)t.input.seek,bank_rc,(unsigned long long)(vt>=request_image_base?vt-request_image_base:vt),t.reason,request_reason(t.reason),t.candidate_stream,t.candidates_checked,t.loop,(unsigned long long)t.frame,t.resource_selector);
    request_trace_logged++;
   }else{
    if(!request_trace_suppressed)logmsg("REQUEST_TRACE_LIMIT limit=%u; 诊断日志达到上限，后续绑定不再逐条记录；语音替换继续运行",VR_TRACE_LOG_LIMIT);
    request_trace_suppressed++;
   }
   request_trace_read++;
  }
  // Producer cannot reuse these slots until their committed snapshot is consumed.
  if(!put(request_state+offsetof(vr_state,trace_read),&request_trace_read,8))return;
 }
}
static int request_known_selector(const vr_bank *b){
 uint32_t id=b->selector&0x1fffffffu,lo=0,hi=request_count;
 if(!id)return 0;
 while(lo<hi){uint32_t mid=lo+(hi-lo)/2;if(request_index[mid].stream<id)lo=mid+1;else hi=mid;}
 return lo<request_count&&request_index[lo].stream==id;
}
static void request_choose_pending(const vr_bank *records,uint32_t count,uint32_t base,int prefer_known,vr_bank *best,uint32_t *best_slot){
 for(uint32_t i=0;i<count;i++){
  const vr_bank *b=&records[i];if(b->lock||b->stage!=VR_WAIT)continue;
  int rank=prefer_known?request_known_selector(b):0,old_rank=*best_slot==UINT32_MAX?-1:prefer_known?request_known_selector(best):0;
  if(*best_slot==UINT32_MAX||rank>old_rank||(rank==old_rank&&b->started_us<best->started_us)){*best=*b;*best_slot=base+i;}
 }
}
static int request_next_pending(int prefer_known,uint32_t *slot,vr_bank *chosen){
 *slot=UINT32_MAX;memset(chosen,0,sizeof *chosen);
 for(uint32_t base=0;base<request_bank_count;base+=32){
  vr_bank batch[32];uint32_t n=request_bank_count-base;if(n>32)n=32;
  if(memio(request_banks+(uint64_t)base*sizeof(vr_bank),batch,(size_t)n*sizeof(vr_bank),false))return 0;
  request_choose_pending(batch,n,base,prefer_known,chosen,slot);
 }
 if(*slot==UINT32_MAX)return 0;
 vr_bank current;if(!request_snapshot(*slot,&current)||memcmp(&current,chosen,sizeof current))return 0;
 return 1;
}
static void request_one(uint32_t slot,const vr_bank *b){
 uint8_t prefix[16]={0},*header=NULL,*data=NULL;uint32_t *reuse=NULL,count=0,size=0,at=0,n=0;uint64_t allocation=0;uint64_t begun=request_ms();const char *skip_reason="header_read";
 if(memio(b->header,prefix,sizeof prefix,false))goto skipped;
 skip_reason="header_layout";if(!awc_layout(prefix,sizeof prefix,&count,&size,&at))goto skipped;
 skip_reason="header_snapshot";
 header=malloc(size);if(!header||memio(b->header,header,size,false)||memcmp(header,prefix,sizeof prefix)||!request_is_same(slot,b))goto skipped;
 memset(request_marks,0,request_count);
 // A selector is a stream identity only when present in the parsed stream table.
 uint32_t selected=b->selector&0x1fffffffu;int selected_present=0;
 if(selected)for(uint32_t i=0;i<count;i++)if((awc_le32(header+at+4*i)&0x1fffffffu)==selected)selected_present=1;
 if(selected_present)request_collect(selected,&n);else for(uint32_t i=0;i<count;i++)request_collect(awc_le32(header+at+4*i)&0x1fffffffu,&n);
 uint64_t game_table=0;int table_rc=memio(b->descriptor+0x40,&game_table,8,false);
 logmsg("REQUEST_HEADER slot=%u resource=%u flags=%04x count=%u size=%u table_offset=%u table_read_rc=%d table_agrees=%d first_stream=%08x selector=%08x selected_present=%d candidates=%u",slot,b->resource,(unsigned)prefix[6]|((unsigned)prefix[7]<<8),count,size,at,table_rc,!table_rc&&game_table==b->header+at,awc_le32(header+at)&0x1fffffffu,b->selector,selected_present,n);
 free(header);header=NULL;skip_reason="no_pack_stream";if(!n)goto skipped;
 skip_reason="prepare_or_publish";
 if(n>16)logmsg("REQUEST_CANDIDATE_LIMIT slot=%u generation=%u total=%u logged=16",slot,b->generation,n);
 uint64_t used=(sizeof(vr_node)+(uint64_t)n*sizeof(vr_entry)+2047)&~2047ull;
 reuse=malloc((size_t)n*sizeof *reuse);if(!reuse)goto skipped;
 for(uint32_t i=0;i<n;i++){
  vf_entry *e=&request_index[request_candidates[i]];reuse[i]=i;
  if(request_format==2)for(uint32_t j=0;j<i;j++){
   vf_entry *p=&request_index[request_candidates[j]];
   if(e->new_data==p->new_data&&e->new_seek==p->new_seek&&e->new_bytes==p->new_bytes&&e->new_seek_bytes==p->new_seek_bytes&&e->new_hash==p->new_hash&&e->reserved==p->reserved){reuse[i]=reuse[j];break;}
  }
  if(request_format==1){used=(used+2047)&~2047ull;used+=e->old_bytes+e->old_seek_bytes;}
  if(reuse[i]==i){used=(used+2047)&~2047ull;used+=e->new_bytes+e->new_seek_bytes;}
 }
 if(used>SIZE_MAX-2047)goto skipped;uint64_t total=used+2047;data=calloc(1,(size_t)used);if(!data)goto skipped;
 vr_node *node=(void*)data;node->allocation_bytes=total;node->count=n;node->slot=slot;node->generation=b->generation;
 vr_entry *entries=(void*)(data+sizeof *node);uint64_t offset=(sizeof *node+(uint64_t)n*sizeof *entries+2047)&~2047ull;
 for(uint32_t i=0;i<n;i++){
  vf_entry *e=&request_index[request_candidates[i]];
  if(i<16)logmsg("REQUEST_CANDIDATE slot=%u generation=%u resource=%u stream=%08x old_bytes=%u old_seek_bytes=%u samples=%u",slot,b->generation,b->resource,e->stream,e->old_bytes,e->old_seek_bytes,e->samples);
  vr_entry *v=&entries[i];
  if(request_format==2){v->fingerprint=1;v->old_data=e->hash;v->old_seek=e->old_data;v->new_samples=(uint32_t)e->old_seek;}
  else{offset=(offset+2047)&~2047ull;v->old_data=offset;v->old_seek=offset+e->old_bytes;offset+=e->old_bytes+e->old_seek_bytes;}
  if(reuse[i]<i){v->new_data=entries[reuse[i]].new_data;v->new_seek=entries[reuse[i]].new_seek;}
  else{offset=(offset+2047)&~2047ull;v->new_data=offset;v->new_seek=offset+e->new_bytes;offset+=e->new_bytes+e->new_seek_bytes;}
  v->old_bytes=e->old_bytes;v->old_seek_bytes=e->old_seek_bytes;v->new_bytes=e->new_bytes;v->new_seek_bytes=e->new_seek_bytes;v->stream=e->stream;v->samples=e->samples;
  if(request_format==1&&(!request_read(e->old_data,data+v->old_data,e->old_bytes)||!request_read(e->old_seek,data+v->old_seek,e->old_seek_bytes)||vf_hash(data+v->old_data,e->old_bytes)!=e->hash)){logmsg("REQUEST_READ_ERROR slot=%u stream=%08x",slot,e->stream);goto skipped;}
  if(reuse[i]==i&&(!request_read(e->new_data,data+v->new_data,e->new_bytes)||!request_read(e->new_seek,data+v->new_seek,e->new_seek_bytes)||vf_hash(data+v->new_data,e->new_bytes)!=e->new_hash||vf_hash(data+v->new_seek,e->new_seek_bytes)!=e->reserved)){logmsg("REQUEST_READ_ERROR slot=%u stream=%08x",slot,e->stream);goto skipped;}
 }
 free(reuse);reuse=NULL;
 if(!request_is_same(slot,b))goto skipped;
 if(request_command(VR_CMD_ALLOC,slot,b->generation,0,total,&allocation)!=1||!allocation)goto skipped;
 uint64_t aligned=(allocation+2047)&~2047ull;node->allocation=allocation;node->entries=aligned+sizeof *node;
 // The node itself is at the allocation base; audio/entries use the aligned image.
 for(uint32_t i=0;i<n;i++){if(!entries[i].fingerprint){entries[i].old_data+=aligned;entries[i].old_seek+=aligned;}entries[i].new_data+=aligned;entries[i].new_seek+=aligned;}
 if(findgame()!=request_pid||!request_write(aligned,data,(size_t)used))goto skipped;
 if(aligned!=allocation&&!put(allocation,node,sizeof *node))goto skipped;
 if(!request_is_same(slot,b))goto skipped;
 {int result=request_command(VR_CMD_PUBLISH,slot,b->generation,allocation,0,NULL);
  if(result==1){logmsg("REQUEST_READY slot=%u generation=%u resource=%u selector=%08x entries=%u bytes=%llu elapsed_ms=%llu",slot,b->generation,b->resource,b->selector,n,(unsigned long long)total,(unsigned long long)(request_ms()-begun));free(data);return;}
  if(result<0){free(data);return;}
 }
skipped:
 free(reuse);free(header);free(data);if(allocation&&!request_broken)request_command(VR_CMD_DISCARD,slot,b->generation,allocation,0,NULL);
 if(!request_broken&&request_is_same(slot,b)){
  request_command(VR_CMD_SKIP,slot,b->generation,0,0,NULL);
  uint32_t raw_flags=(uint32_t)prefix[6]|((uint32_t)prefix[7]<<8),raw_count=awc_le32(prefix+8),raw_size=awc_le32(prefix+12);
  uint64_t raw_table=16+(raw_flags&64?4:0)+(raw_flags&1?2ull*raw_count:0)+(raw_flags&32?4ull*raw_count+4:0);
  const char *detail="非头部布局错误";
  if(!strcmp(skip_reason,"header_layout")){
   if(awc_le32(prefix)!=0x54414441u)detail="头部魔数不符";
   else if(!raw_count)detail="流数量为零";
   else if(raw_count>4096)detail="流数量超过4096";
   else if(raw_size<16)detail="头部长度小于16";
   else if(raw_size>262144)detail="头部长度超过256KiB";
   else detail="流表超出头部边界";
  }
  logmsg("REQUEST_ORIGINAL slot=%u generation=%u resource=%u candidates=%u reason=%s magic=%08x count=%u size=%u selector=%08x raw_flags=%04x raw_count=%u raw_size=%u raw_table=%llu detail=%s",slot,b->generation,b->resource,n,skip_reason,awc_le32(prefix),count,size,b->selector,raw_flags,raw_count,raw_size,(unsigned long long)raw_table,detail);
 }
}
