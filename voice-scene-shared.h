// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "scene-config.h"
#define NI_MAGIC 0x3249564eu
#define NI_SLOTS 16u
#define NI_BIND_RVA 0x83819E0u
#define NI_VTABLE_RVA 0xA3959C8u
typedef struct {uint64_t data,seek;uint32_t bytes,start,count,loop,end,seek_bytes,bank,offset;uint8_t tail[8];} ni_desc;
typedef struct {
 uint64_t old_data,old_seek,new_data,new_seek;
 uint32_t old_bytes,old_seek_bytes,new_bytes,new_seek_bytes;
 uint32_t stream,samples,hits,mid_starts;
} ni_entry;
typedef struct {
 uint32_t sequence,status;uint64_t decoder;ni_desc desc;
 uint32_t codec,channels,rate,call,stream,pad;
} ni_record;
typedef struct {
 uint32_t magic,enabled,alloc_lock,alloc_done;
 uint64_t mallocfn,arena,entries;
 uint32_t entry_count,config_pad;
 uint32_t calls,candidates,matches,miss_data,miss_seek,bad_format,bad_bounds;
 uint32_t write,read,log_lock,dropped;
 ni_record records[NI_SLOTS];
} ni_state;
_Static_assert(sizeof(ni_desc)==0x38,"native descriptor ABI");
_Static_assert(offsetof(ni_desc,seek_bytes)==0x24,"seek ABI");
_Static_assert(sizeof(ni_entry)==64,"scene entry ABI");
_Static_assert(NS_ENTRY_COUNT<=32,"scene table capacity");
_Static_assert(NS_ENTRY_COUNT*sizeof(ni_entry)<=2048,"scene data begins after table");
_Static_assert(sizeof(ni_state)<=0xc00,"native state space");
extern ni_state NST __attribute__((visibility("hidden")));
extern uint8_t NGEN(void*) __attribute__((visibility("hidden")));
extern uint64_t NBIND(void*,const ni_desc*) __attribute__((visibility("hidden")));
uint8_t native_allocate(void*);
uint64_t native_bind(uint8_t*,const ni_desc*);
