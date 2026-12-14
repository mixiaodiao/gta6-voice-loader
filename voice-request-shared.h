// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>
#define VR_MAGIC 0x31515256u
#define VR_CAVE_RVA 0x8F69A00u
#define VR_CAVE_BYTES 0x2600u
#define VR_STATE_RVA 0xE7C5800u
#define VR_DECODERS 4096u /* simultaneous decoder identities, reusable on destruction */
#define VR_WAIT_US 10000000ull
#define VR_TRACE_SLOTS 256u
#define VR_TRACE_LOG_LIMIT 250000u
enum {VR_EMPTY,VR_WAIT,VR_READY,VR_ORIGINAL};
enum {VR_CMD_ALLOC=1,VR_CMD_PUBLISH,VR_CMD_SKIP,VR_CMD_DISCARD};
enum {VR_MATCH_OK,VR_DIFF_BYTES,VR_DIFF_SEEK_SIZE,VR_DIFF_SAMPLES,VR_DIFF_RANGE,VR_DIFF_LOOP,VR_DIFF_OFFSET,VR_DIFF_POINTER,VR_DIFF_DATA,VR_DIFF_SEEK,VR_BIND_INELIGIBLE,VR_BIND_NO_DECODER,VR_BIND_NO_NODE,VR_BIND_STICKY};
typedef struct {uint64_t data,seek;uint32_t bytes,start,count,loop,end,seek_bytes,bank,offset;uint8_t tail[8];} vr_desc;
typedef struct {
 uint64_t sequence,decoder,node;
 vr_desc input;
 uint32_t stage,choice,matched,codec,channels,rate,generation,resource;
 uint32_t reason,candidate_stream,candidates_checked,loop;
 uint64_t frame;
 uint32_t resource_selector,reserved;
} vr_trace;
typedef struct {
 uint64_t old_data,old_seek,new_data,new_seek;
 uint32_t old_bytes,old_seek_bytes,new_bytes,new_seek_bytes,stream,samples;
 uint32_t fingerprint,new_samples;
} vr_entry;
typedef struct vr_node {
 uint64_t next,allocation,allocation_bytes,entries;
 uint32_t count,slot,generation,refs;
} vr_node;
typedef struct {
 uint32_t lock,generation,stage,resource,selector,pad;
 uint64_t bank,descriptor,header,published,started_us;
} vr_bank;
typedef struct {
 uint64_t key,node,entry,retired;
 uint32_t choice,pad;
} vr_decoder;
typedef struct {
 uint32_t magic,enabled,service_lock,active_binds;
 uint64_t mallocfn,freefn,timefn,banks,decoders,bank_base;
 uint32_t bank_count,command,command_sequence,command_done;
 uint32_t command_slot,command_generation,command_result,reserved;
 uint64_t command_bytes,command_pointer,command_output,nodes;
 uint64_t status_calls,held,published,stale,allocations,frees,live_bytes,peak_bytes;
 uint64_t bind_calls,matches,misses,sticky_original,decoder_overflow,timeouts,retire_deferred;
 uint64_t frame_calls,service_calls;
 uint64_t traces,trace_write,trace_read,trace_dropped;
 uint32_t trace_lock,trace_pad;
 uint64_t bank_vtable,discovery_checks,discovery_registered;
 uint32_t discovery_cursor,discovery_pad;
} vr_state;
_Static_assert(sizeof(vr_desc)==0x38,"descriptor ABI");
_Static_assert(sizeof(vr_state)<=0xc00,"state cave");
extern vr_state VRS __attribute__((visibility("hidden")));
extern uint8_t VR_GEN(void*) __attribute__((visibility("hidden")));
extern uint32_t VR_STATUS(void*,uint32_t) __attribute__((visibility("hidden")));
extern void VR_RESET(void*) __attribute__((visibility("hidden")));
extern uint64_t VR_BIND(void*,const vr_desc*) __attribute__((visibility("hidden")));
extern uint8_t VR_DEC_RESET(void*) __attribute__((visibility("hidden")));
extern void VR_DTOR(void*) __attribute__((visibility("hidden")));
extern void VR_DELETE(void*) __attribute__((visibility("hidden")));
uint8_t voice_request_frame(void*);
uint32_t voice_request_status(void*,uint32_t);
void voice_request_reset(void*);
uint64_t voice_request_bind(uint8_t*,const vr_desc*);
uint8_t voice_request_decoder_reset(uint8_t*);
void voice_request_destruct(uint8_t*);
void voice_request_delete(uint8_t*);
