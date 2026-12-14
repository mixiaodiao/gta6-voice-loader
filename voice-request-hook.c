// SPDX-License-Identifier: GPL-3.0-or-later
// No filesystem calls, external-process waits, or disk mapping in these hooks.
#include "voice-request-shared.h"
#define LOAD(p) __atomic_load_n((p),__ATOMIC_SEQ_CST)
#define STORE(p,v) __atomic_store_n((p),(v),__ATOMIC_SEQ_CST)
#define ADD(p,v) __atomic_fetch_add((p),(v),__ATOMIC_SEQ_CST)
#define PTR(t,v) ((t*)(uintptr_t)(v))
static uint32_t r32(const void *v,unsigned o){return *(const uint32_t*)((const uint8_t*)v+o);}
static uint64_t r64(const void *v,unsigned o){return *(const uint64_t*)((const uint8_t*)v+o);}
static int take(uint32_t *p){uint32_t zero=0;return __atomic_compare_exchange_n(p,&zero,1,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);}
static uint64_t now_us(void){struct {int64_t sec,nsec;} t={0,0};if(!VRS.timefn||((int(*)(int,void*))(uintptr_t)VRS.timefn)(4,&t))return 0;return (uint64_t)t.sec*1000000+(uint64_t)t.nsec/1000;}
static void drop(uint64_t p){if(p)ADD(&PTR(vr_node,p)->refs,(uint32_t)-1);}
static int idle(uint8_t *d){return !r64(d,0x7960)&&!r64(d,0x7988)&&!r64(d,0x79c0)&&!r64(d,0x79c8);}
static vr_decoder *decoder(uint8_t *d,int create){
 vr_decoder *slots=PTR(vr_decoder,VRS.decoders);if(!slots)return 0;
 uint64_t key=(uintptr_t)d;uint32_t first=(uint32_t)((key>>4)^(key>>20));
 for(uint32_t n=0;n<VR_DECODERS;n++){vr_decoder *s=&slots[(first+n)&(VR_DECODERS-1)];uint64_t k=LOAD(&s->key);if(k==key)return s;}
 if(create)for(uint32_t n=0;n<VR_DECODERS;n++){vr_decoder *s=&slots[(first+n)&(VR_DECODERS-1)];uint64_t k=0;if(__atomic_compare_exchange_n(&s->key,&k,key,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST))return s;}
 return 0;
}
static vr_bank *bank_slot(void *bank){
 uint64_t p=(uintptr_t)bank;if(p<VRS.bank_base||!VRS.banks)return 0;
 uint64_t delta=p-VRS.bank_base;if(delta%0x870||delta/0x870>=VRS.bank_count)return 0;
 return &PTR(vr_bank,VRS.banks)[delta/0x870];
}
static uint32_t register_loaded(void *bank,uint32_t resource,int background){
 vr_bank *b=bank_slot(bank);if(!b)return 0;
 if(!take(&b->lock)){if(!background)ADD(&VRS.held,1);return 1;}
 uint64_t desc=r64(bank,8),header=desc?r64(PTR(void,desc),0x30):0;
 uint32_t selector=r32(bank,0x1c);uint64_t now=now_us();
 if(!header||!now){STORE(&b->lock,0);return 0;}
 if(b->stage==VR_EMPTY||b->resource!=resource||b->selector!=selector||b->descriptor!=desc||b->header!=header){
  STORE(&b->published,0);b->generation++;b->resource=resource;b->selector=selector;b->bank=(uintptr_t)bank;b->descriptor=desc;b->header=header;b->started_us=now;STORE(&b->stage,VR_WAIT);
  if(background)ADD(&VRS.discovery_registered,1);
 }
 if(b->stage==VR_WAIT&&now-b->started_us>=VR_WAIT_US){STORE(&b->stage,VR_ORIGINAL);ADD(&VRS.timeouts,1);}
 uint32_t result=b->stage==VR_WAIT?1:0;
 STORE(&b->lock,0);if(result==1&&!background)ADD(&VRS.held,1);return result;
}
static void discover_loaded(void){
 if(!LOAD(&VRS.enabled)||!VRS.banks||!VRS.bank_vtable||!VRS.bank_count)return;
 // Bounded registration of resident resources that do not query status again.
 // No I/O, allocation, callback wait or mutation of original bank memory here.
 for(unsigned i=0;i<4;i++){
  uint32_t slot=VRS.discovery_cursor++;if(VRS.discovery_cursor>=VRS.bank_count)VRS.discovery_cursor=0;
  uint8_t *bank=PTR(uint8_t,VRS.bank_base)+(uint64_t)slot*0x870;
  ADD(&VRS.discovery_checks,1);
  if(r64(bank,0)!=VRS.bank_vtable)continue;
  uint32_t resource=r32(bank,0xa8);
  if(resource>=UINT32_MAX-1||VR_STATUS(bank,resource)!=0)continue;
  register_loaded(bank,resource,1);
 }
}
static void service(void){
 ADD(&VRS.service_calls,1);
 if(VRS.magic!=VR_MAGIC||!VRS.mallocfn||!VRS.freefn||!take(&VRS.service_lock))return;
 uint32_t seq=LOAD(&VRS.command_sequence);
 if(seq!=LOAD(&VRS.command_done)){
  uint32_t cmd=VRS.command,slot=VRS.command_slot,result=0;uint64_t output=0;
  if(cmd==VR_CMD_ALLOC&&VRS.command_bytes){output=(uintptr_t)((void*(*)(uint64_t))(uintptr_t)VRS.mallocfn)(VRS.command_bytes);result=output!=0;}
  else if(cmd==VR_CMD_DISCARD&&VRS.command_pointer){((void(*)(void*))(uintptr_t)VRS.freefn)(PTR(void,VRS.command_pointer));result=1;}
  else if((cmd==VR_CMD_PUBLISH||cmd==VR_CMD_SKIP)&&slot<VRS.bank_count){
   vr_bank *b=&PTR(vr_bank,VRS.banks)[slot];
   if(!take(&b->lock)){STORE(&VRS.service_lock,0);return;}
   if(b->generation==VRS.command_generation&&b->stage==VR_WAIT){
    if(cmd==VR_CMD_PUBLISH){vr_node *node=PTR(vr_node,VRS.command_pointer);
     if(node&&node->slot==slot&&node->generation==b->generation&&node->allocation==VRS.command_pointer&&node->refs==0){
      node->next=VRS.nodes;VRS.nodes=(uintptr_t)node;VRS.allocations++;VRS.live_bytes+=node->allocation_bytes;if(VRS.live_bytes>VRS.peak_bytes)VRS.peak_bytes=VRS.live_bytes;
      STORE(&b->published,(uintptr_t)node);STORE(&b->stage,VR_READY);VRS.published++;result=1;
     }
    }else{STORE(&b->stage,VR_ORIGINAL);result=1;}
   }else VRS.stale++;
   STORE(&b->lock,0);
  }
  VRS.command_result=result;VRS.command_output=output;STORE(&VRS.command_done,seq);
 }
 // Retire at most one allocation per service call. A removed node cannot be
 // acquired by a new bind; in-flight binds and existing decoder leases pin it.
 uint64_t *link=&VRS.nodes;
 while(*link){vr_node *n=PTR(vr_node,*link);vr_bank *b=&PTR(vr_bank,VRS.banks)[n->slot];
  if(LOAD(&b->published)!=(uintptr_t)n&&!LOAD(&VRS.active_binds)&&!LOAD(&n->refs)){
   *link=n->next;VRS.live_bytes-=n->allocation_bytes;VRS.frees++;((void(*)(void*))(uintptr_t)VRS.freefn)(PTR(void,n->allocation));break;
  }link=&n->next;
 }
 discover_loaded();
 STORE(&VRS.service_lock,0);
}
uint8_t voice_request_frame(void *w){ADD(&VRS.frame_calls,1);uint8_t r=VR_GEN(w);service();return r;}
uint32_t voice_request_status(void *bank,uint32_t resource){
 service();uint32_t original=VR_STATUS(bank,resource);ADD(&VRS.status_calls,1);
 if(VRS.magic!=VR_MAGIC||!LOAD(&VRS.enabled)||original!=0)return original;
 return register_loaded(bank,resource,0);
}
void voice_request_reset(void *bank){
 VR_RESET(bank);vr_bank *b=bank_slot(bank);if(b&&take(&b->lock)){STORE(&b->published,0);b->generation++;STORE(&b->stage,VR_EMPTY);STORE(&b->lock,0);}
}
static int equal(uint64_t a,uint64_t b,uint32_t n){const uint8_t *x=PTR(uint8_t,a),*y=PTR(uint8_t,b);for(uint32_t i=0;i<n;i++)if(x[i]!=y[i])return 0;return 1;}
static uint64_t content_hash(uint64_t p,uint32_t n){const uint8_t *x=PTR(uint8_t,p);uint64_t h=14695981039346656037ull;for(uint32_t i=0;i<n;i++)h=(h^x[i])*1099511628211ull;return h;}
static uint32_t match_reason(const vr_desc *d,const vr_entry *e){
 if(d->bytes!=e->old_bytes)return VR_DIFF_BYTES;
 if(d->seek_bytes!=e->old_seek_bytes)return VR_DIFF_SEEK_SIZE;
 if(d->count!=e->samples||d->end!=e->samples)return VR_DIFF_SAMPLES;
 if(d->start>=e->samples)return VR_DIFF_RANGE;
 if(d->loop!=UINT32_MAX)return VR_DIFF_LOOP;
 if(d->offset)return VR_DIFF_OFFSET;
 if(!d->data||!d->seek)return VR_DIFF_POINTER;
 if(e->fingerprint){
  if(content_hash(d->data,e->old_bytes)!=e->old_data)return VR_DIFF_DATA;
  if(content_hash(d->seek,e->old_seek_bytes)!=e->old_seek)return VR_DIFF_SEEK;
 }else{
  if(!equal(d->data,e->old_data,e->old_bytes))return VR_DIFF_DATA;
  if(!equal(d->seek,e->old_seek,e->old_seek_bytes))return VR_DIFF_SEEK;
 }
 return VR_MATCH_OK;
}
static void trace_bind(uint8_t *d,const vr_desc *in,int matched,uint32_t reason,uint32_t candidate,uint32_t checked){
 if(!in||!VRS.traces||!LOAD(&VRS.enabled))return;
 if(!take(&VRS.trace_lock)){ADD(&VRS.trace_dropped,1);return;}
 uint64_t w=VRS.trace_write;
 if(w-LOAD(&VRS.trace_read)<VR_TRACE_SLOTS){
  vr_trace *t=&PTR(vr_trace,VRS.traces)[w&(VR_TRACE_SLOTS-1)];STORE(&t->sequence,0);
  t->reason=reason;t->candidate_stream=candidate;t->candidates_checked=checked;t->loop=in->loop;
  t->frame=LOAD(&VRS.frame_calls);t->resource_selector=0;t->reserved=0;
  t->decoder=(uintptr_t)d;t->input=*in;t->matched=(uint32_t)matched;
  t->codec=r32(d,8);t->channels=r32(d,0xe0);t->rate=r32(d,0xdc);
  vr_decoder *s=decoder(d,0);t->choice=s?s->choice:0;
  t->node=0;t->stage=UINT32_MAX;t->generation=0;t->resource=UINT32_MAX;
  if(VRS.banks&&in->bank<VRS.bank_count){vr_bank *b=&PTR(vr_bank,VRS.banks)[in->bank];t->node=LOAD(&b->published);t->stage=LOAD(&b->stage);t->generation=b->generation;t->resource=b->resource;t->resource_selector=b->selector;}
  STORE(&t->sequence,w+1);STORE(&VRS.trace_write,w+1);
 }else ADD(&VRS.trace_dropped,1);
 STORE(&VRS.trace_lock,0);
}
uint64_t voice_request_bind(uint8_t *d,const vr_desc *in){
 ADD(&VRS.active_binds,1);ADD(&VRS.bind_calls,1);vr_desc out;const vr_desc *pass=in;uint32_t reason=VR_BIND_INELIGIBLE,candidate=0,checked=0;
 if(VRS.magic==VR_MAGIC&&LOAD(&VRS.enabled)&&in&&r32(d,8)==11&&r32(d,0xe0)==1&&r32(d,0xdc)==48000){
  vr_decoder *s=decoder(d,1);vr_entry *entry=0;
  if(!s){ADD(&VRS.decoder_overflow,1);reason=VR_BIND_NO_DECODER;}
  else{
   if(s->choice==1){vr_entry *e=PTR(vr_entry,s->entry);candidate=e->stream;checked=1;reason=match_reason(in,e);if(reason==VR_MATCH_OK)entry=e;}
   else if(!s->choice){
    reason=VR_BIND_NO_NODE;s->choice=2; // A miss stays original until the game's decoder reset.
    if(in->bank<VRS.bank_count){vr_bank *b=&PTR(vr_bank,VRS.banks)[in->bank];vr_node *node=PTR(vr_node,LOAD(&b->published));
     if(node){reason=VR_DIFF_BYTES;vr_entry *es=PTR(vr_entry,node->entries);for(uint32_t i=0;i<node->count;i++){uint32_t why=match_reason(in,&es[i]);checked++;if(checked==1||why>reason){reason=why;candidate=es[i].stream;}if(why==VR_MATCH_OK){reason=VR_MATCH_OK;candidate=es[i].stream;entry=&es[i];ADD(&node->refs,1);s->node=(uintptr_t)node;s->entry=(uintptr_t)entry;s->choice=1;break;}}}
    }
   }else {ADD(&VRS.sticky_original,1);reason=VR_BIND_STICKY;}
  }
  if(entry){out=*in;out.data=entry->new_data;out.seek=entry->new_seek;out.bytes=entry->new_bytes;out.seek_bytes=entry->new_seek_bytes;
   if(entry->new_samples&&entry->new_samples!=entry->samples){out.count=out.end=entry->new_samples;out.start=(uint32_t)((uint64_t)in->start*entry->new_samples/entry->samples);}
   pass=&out;ADD(&VRS.matches,1);}else ADD(&VRS.misses,1);
 }
 trace_bind(d,in,pass!=in,reason,candidate,checked);
 uint64_t r=VR_BIND(d,pass);ADD(&VRS.active_binds,(uint32_t)-1);return r;
}
uint8_t voice_request_decoder_reset(uint8_t *d){
 ADD(&VRS.active_binds,1);vr_decoder *s=decoder(d,0);
 // The original reset checks outstanding decoder jobs and can return false.
 // Its successful path may submit another flush job; retain the prior lease.
 uint8_t r=VR_DEC_RESET(d);
 // A successful original call first drained the previous jobs via 0x8372550.
 // The older retired generation is now releasable; retain the just-reset one
 // across the newly submitted flush until a later successful reset/destruction.
 if(r&&s){drop(s->retired);s->retired=s->node;s->node=0;s->entry=0;s->choice=0;}
 ADD(&VRS.active_binds,(uint32_t)-1);return r;
}
static void destroy(uint8_t *d,int deleting){
 ADD(&VRS.active_binds,1);vr_decoder *s=decoder(d,0);int safe=idle(d);
 if(deleting)VR_DELETE(d);else VR_DTOR(d);
 if(s&&safe){drop(s->node);drop(s->retired);s->node=0;s->retired=0;s->entry=0;s->choice=0;STORE(&s->key,0);}else if(s)ADD(&VRS.retire_deferred,1);
 ADD(&VRS.active_binds,(uint32_t)-1);
}
void voice_request_destruct(uint8_t *d){destroy(d,0);}
void voice_request_delete(uint8_t *d){destroy(d,1);}
