#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "opus.h"
#include "voice-awc-layout.h"
#include "voice-full-format.h"
typedef struct {uint32_t id;const uint8_t *data,*seek,*fmt;uint32_t bytes,seekbytes,fmtbytes;} asset;
static FILE *dst,*detail;static uint64_t used=VF_HEADER;static vf_entry *index_entries;static uint32_t count,capacity;
static uint64_t le64(const uint8_t *p){return awc_le32(p)|((uint64_t)awc_le32(p+4)<<32);}
static int write_at(FILE *f,uint64_t off,const void *p,size_t n){return _fseeki64(f,(int64_t)off,SEEK_SET)==0&&fwrite(p,1,n,f)==n;}
static uint64_t append(const void *p,uint32_t n){used=(used+2047u)&~2047ull;uint64_t at=used;if(!write_at(dst,at,p,n)){fputs("pack write failed\n",stderr);exit(3);}used+=n;return at;}
static uint8_t *read_asset(FILE *f,uint64_t off,uint32_t n){if(n<16||n>64u*1024u*1024u)return NULL;uint8_t *b=malloc(n);if(!b)return NULL;if(_fseeki64(f,(int64_t)off,SEEK_SET)||fread(b,1,n,f)!=n){free(b);return NULL;}return b;}
static asset *parse(const uint8_t *b,uint32_t n,uint32_t *count_out){uint32_t count=0,header=0,table=0;if(!awc_layout(b,n,&count,&header,&table)||header>n)return NULL;asset *a=calloc(count,sizeof *a);if(!a)return NULL;uint32_t at=table+4*count;
 for(uint32_t i=0;i<count;i++){uint32_t word=awc_le32(b+table+4*i);a[i].id=word&0x1fffffff;for(uint32_t j=0;j<word>>29;j++){if(at>header||header-at<8){free(a);return NULL;}uint64_t c=le64(b+at);at+=8;uint32_t off=(uint32_t)(c&0xfffffff),size=(uint32_t)((c>>28)&0xfffffff),tag=(uint32_t)(c>>56);if(off>n||size>n-off){free(a);return NULL;}if(tag==0x55){a[i].data=b+off;a[i].bytes=size;}if(tag==0xa3){a[i].seek=b+off;a[i].seekbytes=size;}if(tag==0x76){a[i].fmt=b+off;a[i].fmtbytes=size;}}}
 *count_out=count;return a;
}
// Validate block boundaries and reconstruct A3 using actual packet sample counts.
static int inspect(const asset *a,int decode,uint32_t **seek_out,uint32_t *blocks_out,uint32_t *frames_out){
 if(!a->bytes||a->bytes%2048||a->bytes>4u*1024u*1024u)return 1;
 uint32_t blocks=a->bytes/2048,*seek=calloc(blocks+1,4),frames=0,last=0,used_blocks=0;int empty=0,error=0,err=0;OpusDecoder *dec=NULL;float pcm[960];
 if(!seek)return 2;if(decode){dec=opus_decoder_create(48000,1,&err);if(!dec||err){error=2;goto done;}}
 for(uint32_t i=0;i<blocks;i++){uint32_t at=0,packets=0;const uint8_t *p=a->data+2048*i;seek[i]=frames;
  while(at+2<=2048){uint32_t size=p[at]|((uint32_t)p[at+1]<<8);at+=2;if(!size)break;if(size>2048-at){error=3;goto done;}
   if(empty||opus_packet_get_nb_channels(p+at)!=1||opus_packet_get_nb_samples(p+at,(opus_int32)size,48000)!=960){error=4;goto done;}
   if(decode){if(opus_decode_float(dec,p+at,(opus_int32)size,pcm,960,0)!=960){error=5;goto done;}for(unsigned k=0;k<960;k++)if(!isfinite(pcm[k])){error=5;goto done;}}
   last=frames;frames+=960;at+=size;packets++;
  }
  if(!packets){empty=1;for(unsigned k=0;k<2048;k++)if(p[k]){error=6;goto done;}}else used_blocks=i+1;
 }
 if(!used_blocks){error=7;goto done;}seek[used_blocks]=last;*seek_out=seek;*blocks_out=used_blocks;*frames_out=frames;seek=NULL;
done:if(dec)opus_decoder_destroy(dec);free(seek);return error;
}
static int compare(const void *a,const void *b){const vf_entry *x=a,*y=b;if(x->hash!=y->hash)return x->hash<y->hash?-1:1;if(x->samples!=y->samples)return x->samples<y->samples?-1:1;return x->stream<y->stream?-1:x->stream>y->stream;}
int main(int argc,char **argv){
 if(argc!=6){fputs("usage: converter plan.tsv original.rpf mandarin.rpf output.pack report.jsonl\n",stderr);return 1;}
 FILE *plan=fopen(argv[1],"r"),*old=fopen(argv[2],"rb"),*cn=fopen(argv[3],"rb");dst=fopen(argv[4],"wb+");detail=fopen(argv[5],"w");if(!plan||!old||!cn||!dst||!detail)return 2;
 setvbuf(dst,NULL,_IOFBF,1024*1024);uint8_t blank[VF_HEADER]={0};if(fwrite(blank,1,sizeof blank,dst)!=sizeof blank)return 3;
 uint64_t oldoff,cnoff,unchanged=0,rejected=0,streams=0;uint32_t oldsize,cnsize,banks=0;
 while(fscanf(plan,"%llu %u %llu %u",(unsigned long long*)&oldoff,&oldsize,(unsigned long long*)&cnoff,&cnsize)==4){
  uint8_t *ob=read_asset(old,oldoff,oldsize),*cb=read_asset(cn,cnoff,cnsize);if(!ob||!cb){fputs("source read failure\n",stderr);return 4;}uint32_t on=0,nn=0;asset *oa=parse(ob,oldsize,&on),*ca=parse(cb,cnsize,&nn);if(!oa||!ca){fputs("source AWC parse failure\n",stderr);return 5;}
  for(uint32_t i=0;i<on;i++){asset *a=&oa[i],*b=NULL;streams++;for(uint32_t j=0;j<nn;j++)if(ca[j].id==a->id){b=&ca[j];break;}
   const char *reason=NULL;uint32_t *os=NULL,*ns=NULL,oblocks=0,nblocks=0,oframes=0,nframes=0,samples=0;
   if(!b||!a->data||!b->data||!a->fmt||!b->fmt){reason="missing_chunks";goto skip;}
   if(a->bytes==b->bytes&&!memcmp(a->data,b->data,a->bytes)){unchanged++;continue;}
   if(a->fmtbytes!=b->fmtbytes||a->fmtbytes<32||memcmp(a->fmt,b->fmt,a->fmtbytes)){reason="format_changed";goto skip;}
   samples=awc_le32(a->fmt);if(a->fmt[28]!=11||a->fmt[29]!=1){reason="unsupported_codec_channels";goto skip;}
   if(!samples||samples>48000u*120u||awc_le32(a->fmt+4)!=UINT32_MAX||awc_le32(a->fmt+12)!=samples){reason="duration_or_loop_profile";goto skip;}
   if(inspect(a,0,&os,&oblocks,&oframes)||oblocks*2048!=a->bytes||!a->seek||a->seekbytes!=(oblocks+1)*4||memcmp(os,a->seek,a->seekbytes)){reason="original_seek_profile";goto skip;}
   if(inspect(b,1,&ns,&nblocks,&nframes)){reason="replacement_decode";goto skip;}
   if(nframes<samples+312u){reason="insufficient_samples";goto skip;}
   if(count==capacity){capacity=capacity?capacity*2:4096;if(capacity>VF_MAX_ENTRIES)capacity=VF_MAX_ENTRIES;if(count>=capacity)return 6;vf_entry *p=realloc(index_entries,(size_t)capacity*sizeof *p);if(!p)return 7;index_entries=p;}
   vf_entry e={0};e.hash=vf_hash(a->data,a->bytes);e.old_bytes=a->bytes;e.old_seek_bytes=a->seekbytes;e.new_bytes=nblocks*2048;e.new_seek_bytes=(nblocks+1)*4;e.stream=a->id;e.samples=samples;e.new_hash=vf_hash(b->data,e.new_bytes);
   e.old_data=append(a->data,e.old_bytes);e.old_seek=append(a->seek,e.old_seek_bytes);e.new_data=append(b->data,e.new_bytes);e.new_seek=append(ns,e.new_seek_bytes);index_entries[count++]=e;
   fprintf(detail,"{\"status\":\"accepted\",\"bankOffset\":%llu,\"stream\":\"%08x\",\"samples\":%u,\"originalBytes\":%u,\"newBytes\":%u,\"decodedFrames\":%u}\n",(unsigned long long)oldoff,a->id,samples,a->bytes,e.new_bytes,nframes);
skip:if(reason){rejected++;fprintf(detail,"{\"status\":\"excluded\",\"bankOffset\":%llu,\"stream\":\"%08x\",\"reason\":\"%s\"}\n",(unsigned long long)oldoff,a->id,reason);}free(os);free(ns);
  }
  free(oa);free(ca);free(ob);free(cb);banks++;
  if(banks%250==0){printf("banks=%u streams=%llu changed_accepted=%u unchanged=%llu excluded=%llu bytes=%llu\n",banks,(unsigned long long)streams,count,(unsigned long long)unchanged,(unsigned long long)rejected,(unsigned long long)used);fflush(stdout);fflush(detail);}
 }
 if(!feof(plan))return 8;qsort(index_entries,count,sizeof *index_entries,compare);used=(used+16383)&~16383ull;uint64_t indexoff=used,indexbytes=(uint64_t)count*sizeof(vf_entry);
 if(!write_at(dst,indexoff,index_entries,(size_t)indexbytes))return 9;used+=indexbytes;
 vf_header h={.magic=VF_MAGIC,.version=1,.header_bytes=VF_HEADER,.entry_bytes=sizeof(vf_entry),.file_bytes=used,.index_offset=indexoff,.count=count,.index_crc=vf_crc((uint8_t*)index_entries,(size_t)indexbytes)};
 if(!write_at(dst,0,&h,sizeof h)||fflush(dst))return 10;fclose(dst);fclose(old);fclose(cn);fclose(plan);fclose(detail);free(index_entries);
 printf("COMPLETE banks=%u streams=%llu accepted=%u unchanged=%llu excluded=%llu bytes=%llu\n",banks,(unsigned long long)streams,count,(unsigned long long)unchanged,(unsigned long long)rejected,(unsigned long long)used);return 0;
}
