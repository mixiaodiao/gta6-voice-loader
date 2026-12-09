// A successful module lookup may return handle zero (the main executable).
typedef struct {
 uint32_t handle;
 intptr_t mapped;
 int lookup_rc,memory_ready;
} request_module_probe_result;
static int request_module_probe(pid_t pid,request_module_probe_result *r){
 memset(r,0,sizeof *r);
 r->lookup_rc=kernel_dynlib_handle(pid,"eboot.bin",&r->handle);
 if(r->lookup_rc)return 0;
 r->mapped=kernel_dynlib_mapbase_addr(pid,r->handle);
 if(r->mapped<=0)return 0;
 r->memory_ready=memory_init(pid);
 return r->memory_ready;
}
