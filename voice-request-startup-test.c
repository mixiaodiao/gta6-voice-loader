#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
static uint32_t returned_handle;
static int lookup_rc,memory_ok,map_calls,memory_calls;
static intptr_t returned_base;
static int kernel_dynlib_handle(pid_t pid,const char *name,uint32_t *out){assert(pid==102&&!strcmp(name,"eboot.bin"));*out=returned_handle;return lookup_rc;}
static intptr_t kernel_dynlib_mapbase_addr(pid_t pid,uint32_t h){assert(pid==102&&h==returned_handle);map_calls++;return returned_base;}
static int memory_init(pid_t pid){assert(pid==102);memory_calls++;return memory_ok;}
#include "voice-request-startup.h"
int main(void){
 request_module_probe_result r;
 returned_handle=0;returned_base=0x400000;memory_ok=1;
 assert(request_module_probe(102,&r)&&r.handle==0&&r.mapped==returned_base&&r.memory_ready);
 assert(map_calls==1&&memory_calls==1);
 returned_handle=9;assert(request_module_probe(102,&r)&&r.handle==9);
 lookup_rc=-1;map_calls=memory_calls=0;
 assert(!request_module_probe(102,&r)&&r.lookup_rc==-1&&!map_calls&&!memory_calls&&!r.mapped);
 lookup_rc=0;returned_base=0;assert(!request_module_probe(102,&r)&&map_calls==1&&!memory_calls);
 returned_base=-1;assert(!request_module_probe(102,&r)&&!memory_calls);
 returned_base=0x400000;memory_ok=0;assert(!request_module_probe(102,&r)&&memory_calls==1&&!r.memory_ready);
 memory_ok=1;returned_handle=0;assert(request_module_probe(102,&r)&&r.handle==0);
 puts("PASS module handle zero and nonzero, failed lookup, invalid base, unavailable memory and subsequent recovery");
 return 0;
}
