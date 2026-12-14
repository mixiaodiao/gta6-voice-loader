#include <assert.h>
#include <stdio.h>
#include "voice-awc-layout.h"
static void w32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(i*8));}
int main(void){
 // Actual first dispatch-central PS5 AWC: 1950 streams, 70216-byte header.
 uint8_t p[16]={0x41,0x44,0x41,0x54,1,0,2,0xff,0x9e,7,0,0,0x48,0x12,1,0};
 uint32_t c=0,s=0,t=0;
 assert(awc_layout(p,16,&c,&s,&t)&&c==1950&&s==70216&&t==16);
 w32(p+12,75004);assert(awc_layout(p,16,&c,&s,&t));
 w32(p+12,131072);assert(awc_layout(p,16,&c,&s,&t));
 w32(p+8,2232);w32(p+12,133936);assert(awc_layout(p,16,&c,&s,&t)&&c==2232&&s==133936&&t==16);
 w32(p+8,3356);w32(p+12,201376);assert(awc_layout(p,16,&c,&s,&t)&&c==3356&&s==201376&&t==16);
 w32(p+8,3517);w32(p+12,211036);assert(awc_layout(p,16,&c,&s,&t)&&c==3517&&s==211036&&t==16);
 w32(p+12,262144);assert(awc_layout(p,16,&c,&s,&t));
 w32(p+12,262145);assert(!awc_layout(p,16,&c,&s,&t));
 w32(p+12,70216);w32(p+8,4097);assert(!awc_layout(p,16,&c,&s,&t));
 w32(p+8,1950);w32(p+12,32);assert(!awc_layout(p,16,&c,&s,&t));
 puts("PASS dispatch and log14 large speech headers; 256 KiB cap, stream count and malformed bounds retained");
 return 0;
}
