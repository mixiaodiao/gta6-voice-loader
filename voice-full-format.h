#pragma once
#include <stdint.h>
#include <stddef.h>
#define VF_MAGIC 0x31464e56u /* VNF1 */
#define VF_HEADER 16384u
#define VF_MAX_ENTRIES 2000000u
/* VNF2 keeps the 80-byte record. old_data holds the original seek FNV64;
   old_seek holds replacement sample count (high 32 bits must be zero).
   Original payloads are fingerprinted, not copied to the pack/game. */
typedef struct {
 uint64_t hash,old_data,old_seek,new_data,new_seek;
 uint32_t old_bytes,old_seek_bytes,new_bytes,new_seek_bytes;
 uint32_t stream,samples;
 uint64_t new_hash,reserved;
} vf_entry;
_Static_assert(sizeof(vf_entry)==80,"full pack entry");
typedef struct {
 uint32_t magic,version,header_bytes,entry_bytes;
 uint64_t file_bytes,index_offset;
 uint32_t count,index_crc;
 uint64_t reserved[3];
} vf_header;
_Static_assert(sizeof(vf_header)==64,"full pack header");
static inline uint64_t vf_hash(const uint8_t *p,size_t n){uint64_t h=14695981039346656037ull;for(size_t i=0;i<n;i++)h=(h^p[i])*1099511628211ull;return h;}
static inline uint32_t vf_crc(const uint8_t *p,size_t n){uint32_t c=UINT32_MAX;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned k=0;k<8;k++)c=(c>>1)^((c&1)?0xedb88320u:0);}return c^UINT32_MAX;}
