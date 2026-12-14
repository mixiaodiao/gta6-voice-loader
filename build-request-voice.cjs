const fs=require('fs'),cp=require('child_process'),crypto=require('crypto'),assert=require('assert'),path=require('path');
const version='0.9.26.1214.2';
const config=require('./config.cjs');
const bin=config.compilerBin,sdk=config.sdk,root=path.resolve(config.buildDir);
fs.mkdirSync(root,{recursive:true});
const env={...process.env,PATH:sdk+'/win;'+bin+';'+process.env.PATH,TEMP:root,TMP:root};
require('./make-v2-fixture.cjs');
function run(name,args){const r=cp.spawnSync(bin+'/'+name,args,{env,encoding:'utf8',timeout:300000,maxBuffer:8e6});if(r.status!==0)throw Error((r.error?.message||'')+r.stdout+r.stderr);return r.stdout;}
function execute(exe,args=[]){const r=cp.spawnSync(exe,args,{env,encoding:'utf8',timeout:300000,maxBuffer:8e6});if(r.status!==0)throw Error((r.error?.message||'')+r.stdout+r.stderr);return r.stdout;}
const src=root+'/src';fs.mkdirSync(src,{recursive:true});
for(const f of ['voice-request-shared.h','voice-request-hook.c','voice-request-main.c','voice-request-worker.h','voice-request-startup.h','voice-request-firmware.h','voice-user-config.h','voice-category-filter.h','voice-full-pack.h','voice-full-format.h','voice-awc-layout.h','voice-probe-shared.h','voice-scene-shared.h'])fs.copyFileSync(f,src+'/'+f);
let helpers=fs.readFileSync('voice-probe-main.c','utf8').split('int main(void){')[0].replace('#include "probe-blob.h"','').replace('static FILE *logfile,*events;','').replace('Voice probe: %s','GTA6 中文语音 v" VR_VERSION "（" VR_DISPLAY_VARIANT "）：%s');
helpers=`#define VR_VERSION "${version}"\n#ifdef VR_SMALL\n#define VR_DISPLAY_VARIANT "小范围测试版"\n#else\n#define VR_DISPLAY_VARIANT "完整版"\n#endif\n`+helpers;
const logger=/static void logmsg\(const char \*fmt,\.\.\.\)\{[^\r\n]*\}/g;
assert.equal([...helpers.matchAll(logger)].length,1,'expected unique original logger');
helpers=helpers.replace(logger,()=>fs.readFileSync('voice-request-log.h','utf8'));
fs.writeFileSync(src+'/native-platform.h',helpers);
const common=['-target','x86_64-sie-ps5','-isysroot',sdk,'-isystem',sdk+'/target/include','-I',src,'-Wall','-Wextra','-Werror','-Wno-unused-function','-O2','-fno-stack-protector'];
run('clang-23.exe',['-O2','-Wall','-Wextra','-Werror','voice-request-startup-test.c','-static','-o',root+'/request-startup-test.exe']);
run('clang-23.exe',['-O2','-Wall','-Wextra','-Werror','voice-request-firmware-test.c','-static','-o',root+'/firmware-test.exe']);
console.log(execute(root+'/firmware-test.exe'));
run('clang-23.exe',['-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','voice-config-test.c','-static','-o',root+'/config-test.exe']);
console.log(execute(root+'/config-test.exe')); 
const startupTest=execute(root+'/request-startup-test.exe');fs.writeFileSync(root+'/Startup_Test_Result.txt',startupTest);console.log(startupTest);
run('clang-23.exe',['-O2','-Wall','-Wextra','-Werror','voice-awc-layout-test.c','-static','-o',root+'/awc-layout-test.exe']);
const layoutTest=execute(root+'/awc-layout-test.exe');fs.writeFileSync(root+'/AWC_Layout_Test_Result.txt',layoutTest);console.log(layoutTest);
run('clang-23.exe',[...common,'-Os','-ffreestanding','-fno-builtin','-fno-asynchronous-unwind-tables','-fno-unwind-tables','-mno-sse','-mno-mmx','-c',src+'/voice-request-hook.c','-o',root+'/hook.o']);
fs.writeFileSync(root+'/hook.ld',`ENTRY(voice_request_status)
VRS = 0xE7C5800; VR_GEN = 0x6049F0; VR_STATUS = 0x1C9AFB0; VR_RESET = 0x837FA10;
VR_BIND = 0x83819E0; VR_DEC_RESET = 0x8381990; VR_DTOR = 0x83726D0; VR_DELETE = 0x83909B0;
SECTIONS { . = 0x8F69A00; .text : { *(.text*) } .rodata : { *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) } /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) } }
ASSERT(SIZEOF(.text) <= 0x2600, "Request hook exceeds verified code tail")
ASSERT(SIZEOF(.rodata) == 0, "No read data in execute-only cave")
ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "Unexpected mutable hook data")
`);
run('ld.lld.exe',['-T',root+'/hook.ld','-o',root+'/hook.elf',root+'/hook.o']);run('llvm-objcopy.exe',['-O','binary','--only-section=.text',root+'/hook.elf',root+'/hook.bin']);
const asm=run('llvm-objdump.exe',['-d','--x86-asm-syntax=intel',root+'/hook.elf']);fs.writeFileSync(root+'/hook.asm',asm);
const syms=run('llvm-nm.exe',['--defined-only',root+'/hook.elf']),blob=fs.readFileSync(root+'/hook.bin');assert(blob.length<=0x2600);
function offset(name){const m=syms.match(new RegExp('^([0-9a-f]+) [Tt] '+name+'\\r?$','m'));assert(m,'missing '+name);return parseInt(m[1],16)-0x8f69a00;}
const sites=[['frame',0xa395598,0x6049f0,'voice_request_frame'],['status',0xa3957c8,0x1c9afb0,'voice_request_status'],['bank_reset',0xa3957e0,0x837fa10,'voice_request_reset'],['bind',0xa3959c8,0x83819e0,'voice_request_bind'],['decoder_reset',0xa3959e0,0x8381990,'voice_request_decoder_reset'],['destruct',0xa3959a0,0x83726d0,'voice_request_destruct'],['delete',0xa3959a8,0x83909b0,'voice_request_delete']];
const p=JSON.parse(fs.readFileSync('profiles/engine-profile.json')),image=fs.readFileSync(config.eboot);
assert.equal(crypto.createHash('sha256').update(image).digest('hex'),'206faf4327bb1f6bb7ecbe4ca7f2285711ff17bdbedc42407319b6da1890df51');
const rels=JSON.parse(fs.readFileSync('profiles/binding-xrefs.json')).rels;
function bytes(rva,n){const s=p.segments.find(s=>rva>=s.va&&rva+n<=s.va+s.size);assert(s);return image.subarray(s.off+rva-s.va,s.off+rva-s.va+n);}
let header='typedef struct {const char *name;uint32_t slot,original,hook;uint8_t signature[64];} request_site;\n';
header+='static const unsigned char request_blob[]={'+[...blob].join(',')+'};\nstatic const request_site request_sites[]={\n';
for(const [name,slot,original,symbol]of sites){assert(rels.some(r=>parseInt(r.dest,16)===slot&&parseInt(r.target,16)===original),'vtable relocation '+name);header+=`{"${name}",${slot}u,${original}u,${offset(symbol)}u,{${[...bytes(original,64)].join(',')}}},\n`;}
header+='};\n#define REQUEST_SITE_COUNT (sizeof request_sites / sizeof *request_sites)\n';fs.writeFileSync(src+'/request-blob.h',header);
run('clang-23.exe',['-O2','-Wall','-Wextra','-Werror','voice-request-hook.c','voice-request-host-test.c','-static','-o',root+'/request-host-test.exe']);
const test=execute(root+'/request-host-test.exe');fs.writeFileSync(root+'/Host_Test_Result.txt',test);console.log(test);
for(const variant of ['full']){
 const exe=root+'/request-worker-test-'+variant+'.exe';
 run('clang-23.exe',['-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-I',src,...(variant==='small'?['-DVR_SMALL']:[]),'voice-request-hook.c','voice-request-worker-test.c','-static','-lwinpthread','-o',exe]);
 const result=execute(exe,[root+'/v1-fixture.pack']);
 fs.writeFileSync(root+'/Worker_Test_'+variant+'.txt',result);console.log(result.split(/\r?\n/).filter(x=>x.startsWith('PASS')).join('\n'));
 if(variant==='full'){
  const v2=execute(exe,[root+'/v2-fixture.pack']);
  fs.writeFileSync(root+'/Worker_Test_VNF2.txt',v2);console.log(v2.split(/\r?\n/).filter(x=>x.startsWith('PASS')).join('\n'));
 }
}
for(const variant of ['full']){
 const elf=root+'/gta6-voice-request-'+variant+'.elf';
 run('clang-23.exe',[...common,'-DVR_VARIANT="'+variant+'"',...(variant==='small'?['-DVR_SMALL']:[]),'-nostdlib','-fno-plt','-femulated-tls','-L',sdk+'/target/lib',src+'/voice-request-main.c',sdk+'/target/lib/crt1.o','-lc','-lkernel_web','-lSceLibcInternal','-lSceNet','-o',elf]);
 const b=fs.readFileSync(elf),u64=o=>Number(b.readBigUInt64LE(o));assert.equal(b.subarray(0,4).toString('hex'),'7f454c46');let ds=0,da=0;
 for(let i=0;i<b.readUInt16LE(60);i++){const o=u64(40)+i*b.readUInt16LE(58);if(b.readUInt32LE(o+4)===6){da=u64(o+16);ds=u64(o+32);}}
 assert(ds&&ds%16===0);let dynamics=0;for(let i=0;i<b.readUInt16LE(56);i++){const o=u64(32)+i*b.readUInt16LE(54);if(b.readUInt32LE(o)===2){assert.equal(u64(o+16),da);b.writeBigUInt64LE(BigInt(ds),o+32);b.writeBigUInt64LE(BigInt(ds),o+40);dynamics++;}}assert.equal(dynamics,1);fs.writeFileSync(elf,b);
 const report={version,variant,file:elf,bytes:b.length,sha256:crypto.createHash('sha256').update(b).digest('hex'),hookBytes:blob.length,sites:sites.map(([name,slot,original,symbol])=>({name,slot,original,hook:offset(symbol)})),consoleTested:false,hostLifecycleTestsPassed:true,workerTestsPassed:true,startupTestsPassed:true,automaticGameMonitor:true,startupCallbackWaitMs:120000,runtimeCommandWaitMs:5000,bindDiagnostics:false,fileLogging:false,residentBankDiscovery:true};
 fs.writeFileSync(root+'/Build_Result_'+variant+'.json',JSON.stringify(report,null,2));console.log(JSON.stringify(report));
}


