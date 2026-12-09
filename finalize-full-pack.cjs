const fs=require('fs'),crypto=require('crypto'),assert=require('assert');
const path=require('path');const file=process.argv[2];if(!file)throw Error('Usage: node finalize-full-pack.cjs output.pack');const root=path.dirname(path.resolve(file)),fd=fs.openSync(file,'r+');
function read(off,n){const b=Buffer.alloc(n);assert.equal(fs.readSync(fd,b,0,n,off),n);return b;}
function hash64(b){let h=14695981039346656037n;for(const v of b)h=BigInt.asUintN(64,(h^BigInt(v))*1099511628211n);return h;}
function crc32(b){let c=0xffffffff;for(const v of b){c^=v;for(let k=0;k<8;k++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;}
const h=read(0,64),count=h.readUInt32LE(32),indexAt=Number(h.readBigUInt64LE(24)),index=read(indexAt,count*80);assert.equal(crc32(index),h.readUInt32LE(36));
assert.equal(h.toString('ascii',0,4),'VNF1');assert.equal(h.readUInt32LE(4),1);
for(let i=0;i<count;i++)assert.equal(index.readBigUInt64LE(i*80+72),0n,'Pack already finalized; do not rewrite finalized statistics. Reconvert sources first when creating a new pack.');
const kept=[],conflicts=[],groups=new Map();let duplicates=0;const digest=b=>crypto.createHash('sha256').update(b).digest('hex');
for(let i=0;i<count;i++){
 const e=Buffer.from(index.subarray(i*80,i*80+80)),hash=e.readBigUInt64LE(0).toString(16),oldBytes=e.readUInt32LE(40),seekBytes=e.readUInt32LE(44),samples=e.readUInt32LE(60);
 const ns=read(Number(e.readBigUInt64LE(32)),e.readUInt32LE(52));e.writeBigUInt64LE(hash64(ns),72);
 const key=hash+':'+oldBytes+':'+seekBytes+':'+samples;if(!groups.has(key))groups.set(key,[]);groups.get(key).push({i,e,ns});
 if(i%20000===0)console.log('seek tables verified '+i+'/'+count);
}
for(const group of groups.values()){
 if(group.length===1){kept.push(group[0]);continue;}
 const exact=new Map();for(const x of group){const old=read(Number(x.e.readBigUInt64LE(8)),x.e.readUInt32LE(40)),seek=read(Number(x.e.readBigUInt64LE(16)),x.e.readUInt32LE(44));const key=digest(old)+digest(seek);if(!exact.has(key))exact.set(key,[]);exact.get(key).push(x);}
 for(const same of exact.values()){
  if(same.length===1){kept.push(same[0]);continue;}
  const replacement=new Set(same.map(x=>digest(read(Number(x.e.readBigUInt64LE(24)),x.e.readUInt32LE(48)))+digest(x.ns)));
  if(replacement.size===1){kept.push(same[0]);duplicates+=same.length-1;}
  else conflicts.push({streams:same.map(x=>x.e.readUInt32LE(56).toString(16).padStart(8,'0')),originalIndexes:same.map(x=>x.i),reason:'Identical original bytes/seek/duration map to different replacements; all conflicting records omitted'});
 }
}
kept.sort((a,b)=>a.i-b.i);const updated=Buffer.concat(kept.map(x=>x.e)),bytes=indexAt+updated.length;
assert.equal(fs.writeSync(fd,updated,0,updated.length,indexAt),updated.length);h.writeBigUInt64LE(BigInt(bytes),16);h.writeUInt32LE(kept.length,32);h.writeUInt32LE(crc32(updated),36);assert.equal(fs.writeSync(fd,h,0,64,0),64);fs.ftruncateSync(fd,bytes);fs.closeSync(fd);
const summary={format:'VNF1',version:1,changedStreams:count,compatibleChangedStreams:count,uniqueLookupEntries:kept.length,duplicateAliases:duplicates,ambiguousStreams:conflicts.reduce((n,x)=>n+x.streams.length,0),ambiguousGroups:conflicts,runtimeRequiresRpf:false,originalMatchingDataIncluded:true,fileBytes:bytes,indexOffset:indexAt,indexBytes:updated.length,indexCrc32:h.readUInt32LE(36).toString(16).padStart(8,'0'),runtimeScope:'Previously mapped scripted speech resources; player group without ADAT mapping not covered',runtimeConsoleVerified:false};
fs.writeFileSync(root+'/Full_Pack_Summary.json',JSON.stringify(summary,null,2));
const hash=crypto.createHash('sha256'),stream=fs.createReadStream(file,{highWaterMark:4*1024*1024});stream.on('data',b=>hash.update(b));stream.on('error',e=>{throw e;});stream.on('end',()=>{summary.sha256=hash.digest('hex');fs.writeFileSync(root+'/Full_Pack_Summary.json',JSON.stringify(summary,null,2));fs.writeFileSync(file+'.manifest.json',JSON.stringify(summary,null,2));console.log(JSON.stringify({...summary,ambiguousGroups:conflicts.length}));});
