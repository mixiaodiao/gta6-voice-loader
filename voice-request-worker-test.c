#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <time.h>
#include <sys/types.h>
#include "voice-request-shared.h"
vr_state VRS;
static vr_bank banks[1];static vr_decoder decoders[VR_DECODERS];
static vr_trace traces[VR_TRACE_SLOTS];
static uint8_t bank_memory[0x870],descriptor[128],awc_header[24],decoder_memory[0x7a00];
static vr_desc received;
static const char *host_pack;
static uintptr_t upload_base;static size_t upload_size;static int upload_fault;
static FILE *redirect_open(const char *path,const char *mode){(void)path;return fopen(host_pack,mode);}
static void logmsg(const char *fmt,...){va_list a;va_start(a,fmt);vprintf(fmt,a);putchar('\n');va_end(a);}
static int findgame(void){return 1;}
static int memio(uint64_t p,void *b,size_t n,bool write){if(!p)return -1;if(write)memcpy((void*)(uintptr_t)p,b,n);else memcpy(b,(void*)(uintptr_t)p,n);return 0;}
static int put(uint64_t p,const void *b,size_t n){
 if(upload_fault&&p>=upload_base&&p-upload_base<upload_size){int fault=upload_fault;upload_fault=0;if(fault==1)return 0;voice_request_reset(bank_memory);}
 return !memio(p,(void*)b,n,true);
}
uint8_t VR_GEN(void *p){assert(p);return 0xa5;}
uint32_t VR_STATUS(void *p,uint32_t r){assert(p==bank_memory);(void)r;return 0;}
void VR_RESET(void *p){assert(p==bank_memory);}
uint64_t VR_BIND(void *p,const vr_desc *d){assert(p==decoder_memory);received=*d;return 42;}
uint8_t VR_DEC_RESET(void *p){assert(p==decoder_memory);return 1;}
void VR_DTOR(void *p){assert(p==decoder_memory);}
void VR_DELETE(void *p){assert(p==decoder_memory);}
static void *allocate(uint64_t n){void *p=malloc((size_t)n);upload_base=(uintptr_t)p;upload_size=(size_t)n;return p;}
static int clockfn(int clockid,void *p){(void)clockid;int64_t *v=p;v[0]=1;v[1]=0;return 0;}
static uint64_t test_clock_ms,service_after_ms;
static int worker_clock(int id,struct timespec *t){(void)id;t->tv_sec=(time_t)(test_clock_ms/1000);t->tv_nsec=(long)(test_clock_ms%1000)*1000000;return 0;}
static int service_sleep(unsigned micros){test_clock_ms+=micros/1000;if(test_clock_ms>=service_after_ms)voice_request_frame(decoder_memory);return 0;}
#define fopen redirect_open
#define fseeko _fseeki64
#define ftello _ftelli64
#define usleep service_sleep
#define clock_gettime worker_clock
#include "voice-request-worker.h"
#undef clock_gettime
#undef fopen
static void set32(void *p,unsigned o,uint32_t v){memcpy((uint8_t*)p+o,&v,4);}
static void set64(void *p,unsigned o,uint64_t v){memcpy((uint8_t*)p+o,&v,8);}
int main(int argc,char **argv){
 assert(argc==2);host_pack=argv[1];assert(request_source());
 // A known selector in the last pool chunk wins; the fairness pass picks oldest.
 vr_bank pending[70]={0},selected;uint32_t selected_slot;
 pending[0].stage=VR_WAIT;pending[0].started_us=1;
 pending[69].stage=VR_WAIT;pending[69].started_us=30;pending[69].selector=request_index[0].stream|0x80000000u;
 pending[40]=pending[69];pending[40].started_us=10;pending[40].lock=1;
 pending[50]=pending[69];pending[50].started_us=5;pending[50].stage=VR_READY;
 request_banks=(uintptr_t)pending;request_bank_count=70;
 assert(request_next_pending(1,&selected_slot,&selected)&&selected_slot==69);
 assert(request_next_pending(0,&selected_slot,&selected)&&selected_slot==0);
 pending[0].stage=VR_ORIGINAL;pending[69].stage=VR_READY;
 assert(!request_next_pending(1,&selected_slot,&selected));
 puts("PASS full-pool priority selection, oldest-any fairness, locked and completed records skipped");
 VRS.magic=VR_MAGIC;VRS.enabled=1;VRS.mallocfn=(uintptr_t)allocate;VRS.freefn=(uintptr_t)free;VRS.timefn=(uintptr_t)clockfn;
 VRS.bank_base=(uintptr_t)bank_memory;VRS.bank_count=1;VRS.banks=(uintptr_t)banks;VRS.decoders=(uintptr_t)decoders;
 request_pid=1;request_state=(uintptr_t)&VRS;request_banks=(uintptr_t)banks;request_bank_count=1;request_cursor=0;
 VRS.traces=(uintptr_t)traces;request_trace_address=(uintptr_t)traces;request_pool=(uintptr_t)bank_memory;
 // Exercise the production startup wait with no callback for the first 8 seconds.
 uint64_t bootstrap=0;VRS.enabled=0;service_after_ms=8000;
 assert(request_command_wait(VR_CMD_ALLOC,0,0,0,128,&bootstrap,120000)==1&&bootstrap&&test_clock_ms>=8000);
 assert(!request_broken&&VRS.frame_calls&&VRS.service_calls);
 service_after_ms=0;assert(request_command(VR_CMD_DISCARD,0,0,bootstrap,0,NULL)==1);VRS.enabled=1;
 puts("PASS disabled bootstrap waits for delayed first callback beyond 5 seconds and acknowledges allocation");
 set64(bank_memory,8,(uintptr_t)descriptor);set64(descriptor,0x30,(uintptr_t)awc_header);set32(decoder_memory,8,11);set32(decoder_memory,0xe0,1);set32(decoder_memory,0xdc,48000);
 set32(awc_header,0,0x54414441);set32(awc_header,4,1);set32(awc_header,8,1);set32(awc_header,12,20);set32(awc_header,16,request_index[0].stream);
 if(request_format==2){set32(awc_header,8,2);set32(awc_header,12,24);set32(awc_header,20,request_index[1].stream);}
 VRS.bank_vtable=0x123400;set64(bank_memory,0,VRS.bank_vtable);set32(bank_memory,0xa8,7);
 voice_request_frame(decoder_memory);assert(VRS.status_calls==0&&banks[0].stage==VR_WAIT&&VRS.discovery_registered==1);
 VRS.bank_vtable=0;vr_bank b;assert(request_next_pending(1,&selected_slot,&b)&&selected_slot==0);request_one(selected_slot,&b);
 assert(!request_broken&&banks[0].stage==VR_READY);assert(voice_request_status(bank_memory,7)==0);
 vr_node *n=(void*)(uintptr_t)banks[0].published;assert(n&&n->allocation==(uintptr_t)n&&n->count>0);
 vr_entry *e=(void*)(uintptr_t)n->entries;assert((e->fingerprint||e->old_data%2048==0)&&e->new_data%2048==0);
 if(request_format==2){assert(n->count==2&&e[0].new_data==e[1].new_data&&e[0].new_seek==e[1].new_seek);puts("PASS two original identities share one uploaded Chinese payload");}
 vr_desc d={0};d.data=e->old_data;d.seek=e->old_seek;d.bytes=e->old_bytes;d.seek_bytes=e->old_seek_bytes;d.count=d.end=e->samples;d.loop=UINT32_MAX;
 uint8_t *fixture_original=NULL;
 if(e->fingerprint){
  char p[1024];snprintf(p,sizeof p,"%s.original",host_pack);FILE *f=fopen(p,"rb");assert(f);
  fixture_original=malloc(e->old_bytes+e->old_seek_bytes);assert(fixture_original);
  assert(fread(fixture_original,1,e->old_bytes+e->old_seek_bytes,f)==e->old_bytes+e->old_seek_bytes);fclose(f);
  d.data=(uintptr_t)fixture_original;d.seek=d.data+e->old_bytes;
 }
 assert(voice_request_bind(decoder_memory,&d)==42&&received.data==e->new_data&&received.bytes==e->new_bytes);
 assert(received.count==(e->new_samples?e->new_samples:e->samples)&&received.end==received.count);
 request_drain_trace();assert(VRS.trace_write==1&&VRS.trace_read==1&&request_trace_logged==1);
 puts("PASS production trace consumer reads a committed binding and acknowledges the ring slot");
 // Original-language records remain visible beyond both former logging cutoffs.
 vr_trace saved_trace=traces[0];uint64_t saved_logged=request_trace_logged;
 for(unsigned pass=0;pass<3;pass++){
  uint64_t first=pass==0?250:pass==1?510:770;
  request_trace_read=VRS.trace_read=first;VRS.trace_write=first+32;
  request_trace_logged=pass==0?2048:pass==1?16384:VR_TRACE_LOG_LIMIT;
  uint64_t prior_logged=request_trace_logged;
  for(unsigned j=0;j<32;j++){
   vr_trace *t=&traces[(first+j)&(VR_TRACE_SLOTS-1)];*t=saved_trace;
   t->sequence=first+j+1;t->stage=VR_ORIGINAL;t->node=0;t->matched=0;
   t->choice=2;t->reason=VR_BIND_NO_NODE;t->candidate_stream=0;t->candidates_checked=0;
  }
  request_drain_trace();assert(VRS.trace_read==first+32);
  assert(request_trace_logged==prior_logged+(pass==2?0:32));
  assert(request_trace_suppressed==(pass==2?32:0));
 }
 // Limit each diagnostic pass to 64 records, preserving the rest for next pass.
 request_trace_read=VRS.trace_read=800;VRS.trace_write=900;request_trace_logged=0;
 for(unsigned j=0;j<100;j++){vr_trace *t=&traces[(800+j)&(VR_TRACE_SLOTS-1)];*t=saved_trace;t->sequence=801+j;}
 request_drain_trace();assert(VRS.trace_read==864&&request_trace_logged==64);
 request_drain_trace();assert(VRS.trace_read==900&&request_trace_logged==100);
 puts("PASS bounded diagnostic drain preserves all 100 records across two passes");
 // An uncommitted record cannot be consumed or acknowledged.
 request_trace_read=VRS.trace_read=900;VRS.trace_write=901;
 traces[900&(VR_TRACE_SLOTS-1)].sequence=0;request_drain_trace();assert(VRS.trace_read==900);
 VRS.trace_read=VRS.trace_write=request_trace_read=1;request_trace_logged=saved_logged;request_trace_suppressed=0;
 puts("PASS late original bindings logged after 2048 and 16384; wrapped batches acknowledged; explicit cap; uncommitted record rejected");
 voice_request_reset(bank_memory);voice_request_destruct(decoder_memory);voice_request_frame(decoder_memory);assert(VRS.live_bytes==0&&VRS.frees==1);
 puts("PASS real source index validation, AWC selection, aligned upload, command publication, native matching and reclamation");
 puts("PASS real-source loading starts from resident discovery without a status-hook request");
 // Verify corrupt replacement data cannot be published.
 request_index[0].new_hash^=1;assert(voice_request_status(bank_memory,8)==1);assert(request_snapshot(0,&b));request_one(0,&b);assert(banks[0].stage==VR_ORIGINAL&&!banks[0].published&&!VRS.live_bytes);
 puts("PASS hash mismatch rejected before publication; whole request chooses original");
 request_index[0].new_hash^=1;
 upload_fault=1;assert(voice_request_status(bank_memory,9)==1);assert(request_snapshot(0,&b));request_one(0,&b);
 assert(!request_broken&&banks[0].stage==VR_ORIGINAL&&!banks[0].published&&!VRS.live_bytes);
 puts("PASS failed upload discarded; no partial resource publication");
 upload_fault=2;assert(voice_request_status(bank_memory,10)==1);assert(request_snapshot(0,&b));request_one(0,&b);
 assert(!request_broken&&banks[0].stage==VR_EMPTY&&!banks[0].published&&!VRS.live_bytes);
 puts("PASS resource cancellation during upload rejects stale publication");
 // Runtime commands must still time out, rather than inheriting the startup wait.
 uint64_t runtime_started=test_clock_ms;service_after_ms=test_clock_ms+6000;
 assert(request_command(VR_CMD_ALLOC,0,0,0,128,NULL)==-1&&request_broken);
 assert(test_clock_ms-runtime_started==5000&&VRS.command_done!=VRS.command_sequence);
 // A late callback may still acknowledge a timed-out command; retain that cave.
 service_after_ms=0;service_sleep(1000);assert(VRS.command_done==VRS.command_sequence&&VRS.command_output);
 free((void*)(uintptr_t)VRS.command_output);
 puts("PASS runtime timeout remains 5 seconds; late acknowledgement is not treated as cancellation");
#ifndef VR_SMALL
 fclose(request_pack);
#endif
 free(fixture_original);free(request_index);free(request_candidates);free(request_marks);return 0;
}
