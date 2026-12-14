#pragma once
#include "voice-full-pack.h"
typedef struct {
 uint32_t magic,version,header_bytes,count;
 uint64_t pack_bytes,index_offset;
 uint32_t index_crc,payload_crc,pack_version,entry_bytes;
 uint8_t reserved[16];
} vc_header;
_Static_assert(sizeof(vc_header)==64,"category header");
static int vc_validate(const vc_header *c,const vf_header *h,const uint8_t *categories){
 if(c->magic!=0x31544356u||c->version!=1||c->header_bytes!=64||c->count!=h->count||c->pack_bytes!=h->file_bytes||c->index_offset!=h->index_offset||c->index_crc!=h->index_crc||c->pack_version!=h->version||c->entry_bytes!=h->entry_bytes)return 0;
 for(unsigned i=0;i<16;i++)if(c->reserved[i])return 0;
 if(vf_crc(categories,c->count)!=c->payload_crc)return 0;
 for(uint32_t i=0;i<c->count;i++)if(categories[i]!=1&&categories[i]!=2&&categories[i]!=4)return 0;
 return 1;
}
static uint32_t vc_filter(vf_entry *es,const uint8_t *categories,uint32_t count,unsigned mask){
 uint32_t n=0;for(uint32_t i=0;i<count;i++)if(categories[i]&mask)es[n++]=es[i];return n;
}
static int vc_load(const char *pack,const vf_header *h,vf_entry *es,unsigned mask,uint32_t *count){
 *count=h->count;if(mask==7)return 1;
 char path[320];if(snprintf(path,sizeof path,"%s.categories",pack)>=(int)sizeof path)return 0;
 FILE *f=fopen(path,"rb");if(!f)return 0;vc_header c;
 uint8_t *data=malloc(h->count);int ok=data&&fread(&c,1,sizeof c,f)==sizeof c&&fread(data,1,h->count,f)==h->count&&fgetc(f)==EOF&&!ferror(f)&&vc_validate(&c,h,data);
 fclose(f);if(ok)*count=vc_filter(es,data,h->count,mask);free(data);return ok;
}
