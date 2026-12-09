const fs=require('fs'),path=require('path'),cp=require('child_process'),crypto=require('crypto'),assert=require('assert');
const c=require('./config.cjs'),out=path.resolve(c.packOutput),dir=path.dirname(out);
if(fs.existsSync(out)||fs.existsSync(out+'.partial'))throw Error('Output or partial output exists; choose a new packOutput. Existing pack will not be overwritten.');
const plan=JSON.parse(fs.readFileSync(c.plan));assert(Array.isArray(plan.accepted)&&plan.accepted.length,'Empty plan');
fs.mkdirSync(dir,{recursive:true});fs.mkdirSync(c.buildDir,{recursive:true});
const original=fs.openSync(c.originalRpf,'r'),mandarin=fs.openSync(c.mandarinRpf,'r');
function verify(fd,x){assert(Number.isSafeInteger(x.absoluteOffset)&&x.absoluteOffset>=0&&Number.isSafeInteger(x.size)&&x.size>=16&&x.size<=64*1024*1024);assert(/^[0-9a-f]{64}$/i.test(x.sha256));const b=Buffer.alloc(x.size);assert.equal(fs.readSync(fd,b,0,b.length,x.absoluteOffset),b.length,'Source short read');assert.equal(crypto.createHash('sha256').update(b).digest('hex'),x.sha256,'Source changed: regenerate mapping, never reuse old offsets blindly');assert.equal(b.toString('ascii',0,4),'ADAT');}
try{for(const [i,p] of plan.accepted.entries()){verify(original,p.ps5);verify(mandarin,p.xbox);if(i%1000===0)console.log('Verified AWC source pairs '+i+'/'+plan.accepted.length);}}finally{fs.closeSync(original);fs.closeSync(mandarin);}
const tsv=path.join(c.buildDir,'sources.tsv');fs.writeFileSync(tsv,[...plan.accepted].sort((a,b)=>a.ps5.absoluteOffset-b.ps5.absoluteOffset).map(p=>`${p.ps5.absoluteOffset} ${p.ps5.size} ${p.xbox.absoluteOffset} ${p.xbox.size}`).join('\n')+'\n');
function run(exe,args){const r=cp.spawnSync(exe,args,{stdio:'inherit',env:{...process.env,PATH:c.compilerBin+';'+process.env.PATH,TEMP:c.buildDir,TMP:c.buildDir}});if(r.error)throw r.error;if(r.status!==0)throw Error('Command failed '+exe+' exit '+r.status);}
const exe=path.join(c.buildDir,'voice-full-convert.exe');
run(path.join(c.compilerBin,'clang.exe'),['-O2','-Wall','-Wextra','-Werror','-I',path.join(c.opusSource,'include'),'voice-full-convert.c',path.join(c.opusBuildRoot,'build/opus-host/libopus.a'),'-static','-lwinpthread','-o',exe]);
run(exe,[tsv,c.originalRpf,c.mandarinRpf,out+'.partial',out+'.conversion.jsonl']);
run(process.execPath,['finalize-full-pack.cjs',out+'.partial']);
fs.renameSync(out+'.partial',out);fs.renameSync(out+'.partial.manifest.json',out+'.manifest.json');
console.log('Finalized pack: '+out+' (read conversion.jsonl for exclusions)');
