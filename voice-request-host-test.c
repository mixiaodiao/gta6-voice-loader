#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice-request-shared.h"
vr_state VRS;
static uint8_t bank_memory[0x870],descriptor[128],header[64],dec_memory[0x7a00];
static vr_bank banks[1];static vr_decoder decoders[VR_DECODERS];
static vr_trace traces[VR_TRACE_SLOTS];
static uint64_t fake_us=1000000;static uint32_t original_status,reset_ok=1;
static unsigned binds,frames,frees,original_resets;static vr_desc received;
uint8_t VR_GEN(void *p){assert(p);frames++;return 0xa5;}
uint32_t VR_STATUS(void *p,uint32_t id){assert(p==bank_memory);(void)id;return original_status;}
void VR_RESET(void *p){assert(p==bank_memory);original_resets++;}
uint64_t VR_BIND(void *p,const vr_desc *d){assert(p==dec_memory);binds++;received=*d;return 0x1122334455667788ull;}
uint8_t VR_DEC_RESET(void *p){assert(p==dec_memory);return (uint8_t)reset_ok;}
void VR_DTOR(void *p){assert(p==dec_memory);}
void VR_DELETE(void *p){assert(p==dec_memory);}
static void *allocate(uint64_t bytes){return malloc((size_t)bytes);}
static void release(void *p){frees++;free(p);}
static int clockfn(int id,void *out){assert(id==4);int64_t *v=out;v[0]=(int64_t)(fake_us/1000000);v[1]=(int64_t)(fake_us%1000000)*1000;return 0;}
static void set32(void *p,unsigned at,uint32_t v){memcpy((uint8_t*)p+at,&v,4);}
static void set64(void *p,unsigned at,uint64_t v){memcpy((uint8_t*)p+at,&v,8);}
static void command(uint32_t op,uint64_t ptr,uint64_t bytes,uint32_t generation){
 VRS.command=op;VRS.command_slot=0;VRS.command_pointer=ptr;VRS.command_bytes=bytes;VRS.command_generation=generation;VRS.command_sequence++;
 assert(voice_request_frame(dec_memory)==0xa5);assert(VRS.command_done==VRS.command_sequence);
}
static vr_node *make_node(void){
 command(VR_CMD_ALLOC,0,4096,banks[0].generation);assert(VRS.command_result);
 vr_node *n=(void*)(uintptr_t)VRS.command_output;memset(n,0,4096);
 n->allocation=(uintptr_t)n;n->allocation_bytes=4096;n->entries=(uintptr_t)(n+1);n->count=1;n->generation=banks[0].generation;
 vr_entry *e=(void*)(n+1);e->old_data=(uintptr_t)n+512;e->old_seek=(uintptr_t)n+528;e->new_data=(uintptr_t)n+2048;e->new_seek=(uintptr_t)n+2080;
 e->old_bytes=16;e->old_seek_bytes=8;e->new_bytes=32;e->new_seek_bytes=12;e->samples=48000;e->stream=0x1234;
 memset((void*)(uintptr_t)e->old_data,0x31,16);memset((void*)(uintptr_t)e->old_seek,0x32,8);memset((void*)(uintptr_t)e->new_data,0x41,32);return n;
}
static vr_desc desc_for(vr_node *n){vr_entry *e=(void*)(uintptr_t)n->entries;vr_desc d={0};d.data=e->old_data;d.seek=e->old_seek;d.bytes=e->old_bytes;d.seek_bytes=e->old_seek_bytes;d.count=d.end=e->samples;d.loop=UINT32_MAX;return d;}
int main(void){
 VRS.magic=VR_MAGIC;VRS.enabled=1;VRS.mallocfn=(uintptr_t)allocate;VRS.freefn=(uintptr_t)release;VRS.timefn=(uintptr_t)clockfn;
 VRS.bank_base=(uintptr_t)bank_memory;VRS.bank_count=1;VRS.banks=(uintptr_t)banks;VRS.decoders=(uintptr_t)decoders;
 VRS.traces=(uintptr_t)traces;
 set64(bank_memory,8,(uintptr_t)descriptor);set64(descriptor,0x30,(uintptr_t)header);set32(dec_memory,8,11);set32(dec_memory,0xe0,1);set32(dec_memory,0xdc,48000);
 assert(voice_request_status(bank_memory,7)==1&&banks[0].stage==VR_WAIT);
 uint32_t generation=banks[0].generation;vr_node *n=make_node();command(VR_CMD_PUBLISH,(uintptr_t)n,0,generation);assert(VRS.command_result&&banks[0].published==(uintptr_t)n);
 assert(voice_request_status(bank_memory,7)==0);
 vr_desc d=desc_for(n),before=d;unsigned prior=binds;
 assert(voice_request_bind(dec_memory,&d)==0x1122334455667788ull&&binds==prior+1);assert(received.data==((vr_entry*)(n+1))->new_data&&n->refs==1&&!memcmp(&before,&d,sizeof d));
 assert(VRS.trace_write==1&&traces[0].sequence==1&&traces[0].matched==1&&traces[0].stage==VR_READY);
 assert(traces[0].node==(uintptr_t)n&&traces[0].choice==1&&!memcmp(&traces[0].input,&before,sizeof before));
 assert(traces[0].reason==VR_MATCH_OK&&traces[0].candidate_stream==0x1234&&traces[0].candidates_checked==1);
 vr_desc wrong=d;wrong.bytes++;
 voice_request_bind(dec_memory,&wrong);assert(received.data==wrong.data&&traces[1].reason==VR_DIFF_BYTES);
 uint8_t changed[16];memset(changed,0x99,sizeof changed);wrong=d;wrong.data=(uintptr_t)changed;
 voice_request_bind(dec_memory,&wrong);assert(received.data==wrong.data&&traces[2].reason==VR_DIFF_DATA);
 uint8_t changed_seek[8];memset(changed_seek,0x99,sizeof changed_seek);wrong=d;wrong.seek=(uintptr_t)changed_seek;
 voice_request_bind(dec_memory,&wrong);assert(received.data==wrong.data&&traces[3].reason==VR_DIFF_SEEK);
 voice_request_bind(dec_memory,&d);assert(traces[4].matched&&traces[4].reason==VR_MATCH_OK);
 // No mid-line language switch: late publication does not change an English choice.
 assert(voice_request_decoder_reset(dec_memory));voice_request_reset(bank_memory);assert(voice_request_status(bank_memory,8)==1);
 voice_request_bind(dec_memory,&d);assert(received.data==d.data);
 vr_node *n2=make_node();command(VR_CMD_PUBLISH,(uintptr_t)n2,0,banks[0].generation);assert(VRS.command_result);
 vr_desc d2=desc_for(n2);voice_request_bind(dec_memory,&d2);assert(received.data==d2.data&&n2->refs==0);
 assert(traces[VRS.trace_write-1].reason==VR_BIND_STICKY&&traces[VRS.trace_write-1].candidates_checked==0);
 assert(voice_request_decoder_reset(dec_memory));voice_request_bind(dec_memory,&d2);assert(received.data==((vr_entry*)(n2+1))->new_data&&n2->refs==1);
 puts("PASS readiness gate, immutable descriptor, return preservation, sticky whole-line language choice");
 // Failed reset cannot retire the active buffer.
 reset_ok=0;assert(!voice_request_decoder_reset(dec_memory));assert(n2->refs==1);reset_ok=1;
 // Successful reset with an outstanding job keeps the old generation pinned.
 set64(dec_memory,0x7960,0x1234);assert(voice_request_decoder_reset(dec_memory));assert(n2->refs==1);
 voice_request_reset(bank_memory);unsigned old_frees=frees;voice_request_frame(dec_memory);assert(n2->refs==1&&frees>=old_frees);
 set64(dec_memory,0x7960,0);assert(voice_request_decoder_reset(dec_memory));voice_request_frame(dec_memory);assert(VRS.live_bytes==0);
 puts("PASS failed reset and pending decoder job retain data; idle/reset releases retired allocations");
 // Late worker completion is rejected when the bank is reused.
 assert(voice_request_status(bank_memory,9)==1);vr_node *stale=make_node();uint32_t stale_generation=banks[0].generation;
 voice_request_reset(bank_memory);assert(voice_request_status(bank_memory,10)==1);command(VR_CMD_PUBLISH,(uintptr_t)stale,0,stale_generation);assert(!VRS.command_result&&!banks[0].published);command(VR_CMD_DISCARD,(uintptr_t)stale,0,0);assert(VRS.command_result);
 fake_us+=VR_WAIT_US;assert(voice_request_status(bank_memory,10)==0&&banks[0].stage==VR_ORIGINAL);assert(VRS.timeouts==1);
 puts("PASS cancelled generations reject stale publication; missing worker times out without a callback wait");
 // Exercise cumulative use far beyond the withdrawn 8 MiB/256-entry quota.
 for(unsigned i=0;i<3000;i++){
  voice_request_reset(bank_memory);assert(voice_request_status(bank_memory,100+i)==1);vr_node *x=make_node();command(VR_CMD_PUBLISH,(uintptr_t)x,0,banks[0].generation);assert(VRS.command_result);
  assert(voice_request_decoder_reset(dec_memory));vr_desc v=desc_for(x);voice_request_bind(dec_memory,&v);assert(received.data==((vr_entry*)(x+1))->new_data);
  voice_request_reset(bank_memory);voice_request_destruct(dec_memory);voice_request_frame(dec_memory);assert(VRS.live_bytes==0);
 }
 assert(VRS.allocations==VRS.frees&&frames>3000&&original_resets>3000);printf("PASS %llu published generations, %llu bytes peak; no cumulative cache ceiling\n",(unsigned long long)VRS.allocations,(unsigned long long)VRS.peak_bytes);
 assert(VRS.trace_dropped>0&&VRS.trace_write==VR_TRACE_SLOTS);
 VRS.trace_read=VRS.trace_write;
 voice_request_bind(dec_memory,&d);
 assert(VRS.trace_write==VR_TRACE_SLOTS+1&&traces[0].sequence==VR_TRACE_SLOTS+1&&!traces[0].matched);
 puts("PASS trace captures original descriptor and slot state; full trace queue never blocks replacement; ring reuse works");
 // Resident bank: no status hook is ever called on this request.
 voice_request_destruct(dec_memory);voice_request_reset(bank_memory);
 VRS.bank_vtable=0x123400;set64(bank_memory,0,VRS.bank_vtable);set32(bank_memory,0xa8,9000);
 uint64_t checks=VRS.status_calls,registered=VRS.discovery_registered;
 voice_request_frame(dec_memory);
 assert(VRS.status_calls==checks&&VRS.discovery_registered==registered+1&&banks[0].stage==VR_WAIT&&banks[0].resource==9000);
 uint32_t resident_generation=banks[0].generation;voice_request_frame(dec_memory);
 assert(banks[0].generation==resident_generation&&VRS.discovery_registered==registered+1);
 vr_node *resident=make_node();command(VR_CMD_PUBLISH,(uintptr_t)resident,0,resident_generation);
 vr_desc resident_desc=desc_for(resident);voice_request_bind(dec_memory,&resident_desc);
 assert(received.data==((vr_entry*)(resident+1))->new_data&&VRS.status_calls==checks);
 VRS.bank_vtable=0;voice_request_reset(bank_memory);voice_request_destruct(dec_memory);voice_request_frame(dec_memory);
 assert(!VRS.live_bytes);
 // Different object layouts and non-ready banks must not be registered.
 VRS.bank_vtable=0x123400;set64(bank_memory,0,0x999900);voice_request_frame(dec_memory);assert(banks[0].stage==VR_EMPTY);
 set64(bank_memory,0,VRS.bank_vtable);original_status=1;voice_request_frame(dec_memory);assert(banks[0].stage==VR_EMPTY);
 VRS.bank_vtable=0;original_status=0;
 puts("PASS resident bank registers and replaces without status calls; duplicate scans, alternate layouts and non-ready banks are handled");
 // Release disables trace storage entirely; replacement and reclamation must work.
 VRS.traces=0;uint64_t trace_before=VRS.trace_write;
 voice_request_reset(bank_memory);assert(voice_request_status(bank_memory,4100)==1);
 vr_node *quiet=make_node();command(VR_CMD_PUBLISH,(uintptr_t)quiet,0,banks[0].generation);
 assert(VRS.command_result);assert(voice_request_decoder_reset(dec_memory));
 vr_desc quiet_desc=desc_for(quiet);voice_request_bind(dec_memory,&quiet_desc);
 assert(received.data==((vr_entry*)(quiet+1))->new_data&&VRS.trace_write==trace_before);
 voice_request_reset(bank_memory);voice_request_destruct(dec_memory);voice_request_frame(dec_memory);assert(!VRS.live_bytes);
 puts("PASS release without trace storage still replaces audio and reclaims memory");
 original_status=2;assert(voice_request_status(bank_memory,4000)==2);original_status=3;assert(voice_request_status(bank_memory,4000)==3);
 puts("PASS original failed/unknown states preserved. These are host tests, not console validation.");return 0;
}
