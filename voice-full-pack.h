#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice-full-format.h"
static int vf_span(uint64_t p,uint32_t n,const vf_header *h){return p>=VF_HEADER&&p<h->index_offset&&n&&n<=h->index_offset-p;}
static int vf_check_header(const vf_header *h,uint64_t size){
 if(h->magic!=VF_MAGIC||(h->version!=1&&h->version!=2)||h->header_bytes!=VF_HEADER||h->entry_bytes!=sizeof(vf_entry)||!h->count||h->count>VF_MAX_ENTRIES||h->file_bytes!=size||size>128ull*1024*1024*1024)return 1;
 if(h->index_offset<VF_HEADER||h->index_offset>size||(uint64_t)h->count*sizeof(vf_entry)!=size-h->index_offset||h->index_offset%16384)return 2;
 for(unsigned i=0;i<3;i++)if(h->reserved[i])return 3;return 0;
}
static int vf_check_index(const vf_header *h,const vf_entry *entries){
 if(vf_crc((const uint8_t*)entries,(size_t)h->count*sizeof(vf_entry))!=h->index_crc)return 4;
 for(uint32_t i=0;i<h->count;i++){const vf_entry *e=&entries[i];if((i&&e->hash<entries[i-1].hash)||e->stream>0x1fffffff||!e->samples||e->samples>48000u*120u)return 5;
  if(h->version==1&&(!vf_span(e->old_data,e->old_bytes,h)||!vf_span(e->old_seek,e->old_seek_bytes,h)))return 6;
  if(h->version==2&&(!e->old_seek||e->old_seek>48000u*120u))return 6;
  if(!vf_span(e->new_data,e->new_bytes,h)||!vf_span(e->new_seek,e->new_seek_bytes,h)||!e->old_bytes)return 6;
  if((h->version==1&&(e->old_data%2048||e->old_seek%4))||e->new_data%2048||e->new_seek%4||e->old_bytes%2048||e->new_bytes%2048||e->old_bytes>4u*1024*1024||e->new_bytes>4u*1024*1024)return 7;
  if(e->old_seek_bytes!=(e->old_bytes/2048+1)*4||e->new_seek_bytes!=(e->new_bytes/2048+1)*4)return 8;
 }return 0;
}
