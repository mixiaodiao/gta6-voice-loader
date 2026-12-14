#include <assert.h>
#include "voice-user-config.h"
#include "voice-category-filter.h"
static void parse(const char *s,unsigned expected,int valid){char b[1024];strcpy(b,s);unsigned m=7;assert(voice_config_parse(b,&m)==valid);if(valid)assert(m==expected);}
int main(void){
 assert(request_enabled==7);parse("",7,1);parse(voice_config_default,7,1);parse("police=0",6,1);
 parse("\xef\xbb\xbf # test\r\n police = 1 ; yes\r\nmain=0\nothers=0\n",1,1);
 parse("police=0\nmain=0\nothers=0",0,1);parse("police=2",7,0);parse("polcie=1",7,0);parse("main=",7,0);
 vf_header h={.version=2,.entry_bytes=80,.file_bytes=40960,.index_offset=40000,.count=3,.index_crc=123};
 uint8_t cats[]={1,2,4};vc_header c={.magic=0x31544356,.version=1,.header_bytes=64,.count=3,.pack_bytes=40960,.index_offset=40000,.index_crc=123,.payload_crc=vf_crc(cats,3),.pack_version=2,.entry_bytes=80};
 assert(vc_validate(&c,&h,cats));c.index_crc++;assert(!vc_validate(&c,&h,cats));c.index_crc--;cats[1]=4;assert(!vc_validate(&c,&h,cats));cats[1]=2;
 for(unsigned mask=0;mask<8;mask++){vf_entry e[3]={{.stream=10},{.stream=20},{.stream=30}};uint32_t n=vc_filter(e,cats,3,mask),at=0;for(unsigned i=0;i<3;i++)if(mask&cats[i])assert(e[at++].stream==(i+1)*10);assert(at==n);}
 vf_entry entries[3]={{.stream=10},{.stream=20},{.stream=30}};uint32_t kept=0;
 const char *testpack="config-test-fixture.pack";
 const char *testcat="config-test-fixture.pack.categories";
 remove(testcat);assert(vc_load(testpack,&h,entries,7,&kept)&&kept==3);assert(!vc_load(testpack,&h,entries,1,&kept));
 FILE *f=fopen(testcat,"wb");assert(f);assert(fwrite(&c,1,sizeof c,f)==sizeof c);assert(fwrite(cats,1,3,f)==3);assert(!fclose(f));
 assert(vc_load(testpack,&h,entries,1,&kept)&&kept==1&&entries[0].stream==10);
 h.index_crc++;assert(!vc_load(testpack,&h,entries,1,&kept));h.index_crc--;
 f=fopen(testcat,"ab");assert(f);fputc(1,f);fclose(f);assert(!vc_load(testpack,&h,entries,1,&kept));remove(testcat);
 puts("PASS config defaults, BOM/CRLF/comments, invalid options, category identity/CRC and all 8 switch combinations; missing/mismatched/trailing category files rejected");return 0;
}
