const fs=require('fs'),cp=require('child_process');
const config=require('./config.cjs');
const root=config.opusBuildRoot,src=config.opusSource,bin=config.compilerBin,sdk=config.sdk;
const platform=process.argv[2]||'host',dir=root+'/build/opus-'+platform;fs.mkdirSync(dir,{recursive:true});
function list(file,key){const t=fs.readFileSync(src+'/'+file,'utf8').replace(/\\\r?\n/g,' ');const m=t.match(new RegExp('^'+key+'\\s*=([^\\r\\n]*)','m'));if(!m)throw Error(key);return m[1].trim().split(/\s+/);}
const files=[...list('opus_sources.mk','OPUS_SOURCES'),...list('opus_sources.mk','OPUS_SOURCES_FLOAT'),...list('celt_sources.mk','CELT_SOURCES'),...list('silk_sources.mk','SILK_SOURCES'),...list('silk_sources.mk','SILK_SOURCES_FLOAT')];
const common=['-O2','-DOPUS_BUILD','-DUSE_ALLOCA','-DHAVE_LRINT','-DHAVE_LRINTF','-Dalloca=__builtin_alloca',...['','include','celt','silk','silk/float'].flatMap(p=>['-I',src+'/'+p]),...(platform==='ps5'?['-target','x86_64-sie-ps5','-isysroot',sdk,'-isystem',sdk+'/target/include','-fPIC','-fno-stack-protector']:[])];
const queue=files.slice(),objects=[];
(async()=>{await Promise.all(Array.from({length:4},async()=>{while(queue.length){const file=queue.shift(),out=dir+'/'+file.replaceAll('/','_')+'.o';objects.push(out);if(fs.existsSync(out))continue;await new Promise((resolve,reject)=>{const p=cp.spawn(bin+'/clang.exe',[...common,'-c',src+'/'+file,'-o',out]);let err='';p.stderr.on('data',b=>err+=b);p.on('error',reject);p.on('close',code=>code?reject(Error(file+': '+err)):resolve());});}}));const r=cp.spawnSync(bin+'/llvm-ar.exe',['rcs',dir+'/libopus.a',...objects],{encoding:'utf8'});if(r.status)throw Error(r.stderr);console.log(platform+' libopus: '+files.length+' source files');})().catch(e=>{console.error(e.message);process.exitCode=1;});
