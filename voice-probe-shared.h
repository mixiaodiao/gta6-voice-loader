// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>
#define VP_MAGIC 0x31505647u
#define VP_STATE_RVA 0xE7C5800u
#define VP_CAVE_RVA 0x8F6B9A0u
#define VP_VTABLE_RVA 0xA395598u
#define VP_ORIGINAL_RVA 0x6049F0u
#define VP_SLOTS 8u
#define VP_SNAPSHOT 0x118u
typedef struct {uint64_t object,decoder;uint32_t key,last_call;} vp_seen;
typedef struct {uint32_t sequence,result;uint64_t object;uint32_t call,pad;uint8_t snapshot[VP_SNAPSHOT];} vp_record;
typedef struct {uint32_t magic,enabled,lock,calls,dropped,write,read,pad;vp_seen seen[16];vp_record records[VP_SLOTS];uint32_t tone_enabled,tone_hits;uint64_t mallocfn,speech;uint32_t sample_count,speech_ready,alloc_lock,start_tick,start_valid;uint32_t live_calls,alloc_attempts,alloc_status,alloc_bytes;} vp_state;
_Static_assert(sizeof(vp_state)<=0xC00,"State exceeds reserved region");
_Static_assert(sizeof(vp_record)==304,"Record ABI");
static inline void vp_initialize(vp_state *s){
 *s=(vp_state){0};s->magic=VP_MAGIC;s->enabled=1;
#if defined(VP_TONE_DEBUG) || defined(VP_LIVE_VOICE)
 s->tone_enabled=1;
#endif
}
extern vp_state VST __attribute__((visibility("hidden")));
extern uint8_t GENF(void*) __attribute__((visibility("hidden")));
uint8_t voice_probe_frame(uint8_t *wp);
