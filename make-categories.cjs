// VCT1 sidecar writer. Input keys use complete original identity, never stream alone.
const fs=require('fs'),assert=require('assert');
const [pack,mapfile,out=pack+'.categories']=process.argv.slice(2);
if(!pack||!mapfile)throw Error('Usage: node make-categories.cjs PACK CATEGORY_MAP_JSON [OUTPUT]');
const map=JSON.parse(fs.readFileSync(mapfile,'utf8'));
function crc(b){let c=0xffffffff;for(const x of b){c^=x;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0)}return (c^0xffffffff)>>>0;}
function hash(b){let h=14695981039346656037n;for(const x of b)h=BigInt.asUintN(64,(h^BigInt(x))*1099511628211n);return h;}
const fd=fs.openSync(pack,'r');function read(at,n){const b=Buffer.alloc(n);assert.equal(fs.readSync(fd,b,0,n,at),n);return b;}
const h=read(0,64),version=h.readUInt32LE(4),count=h.readUInt32LE(32),indexAt=Number(h.readBigUInt64LE(24)),total=fs.fstatSync(fd).size;
assert.equal(h.toString('ascii',0,4),'VNF1');assert([1,2].includes(version));assert.equal(h.readUInt32LE(8),16384);assert.equal(h.readUInt32LE(12),80);assert(count>0&&count<=2000000);assert.equal(BigInt(total),h.readBigUInt64LE(16));assert.equal(indexAt+count*80,total);
const index=read(indexAt,count*80);assert.equal(crc(index),h.readUInt32LE(36));const categories=Buffer.alloc(count),counts={police:0,main:0,others:0};
for(let i=0;i<count;i++){const e=index.subarray(i*80,(i+1)*80),ob=e.readUInt32LE(40),sb=e.readUInt32LE(44);let seekHash=e.readBigUInt64LE(8);if(version===1){const p=Number(e.readBigUInt64LE(16));assert(p>=16384&&p+sb<=indexAt);seekHash=hash(read(p,sb));}
 const key=[e.readBigUInt64LE(0).toString(16).padStart(16,'0'),seekHash.toString(16).padStart(16,'0'),ob,sb,e.readUInt32LE(60),e.readUInt32LE(56).toString(16).padStart(8,'0')].join(':');
 const name=map[key],category={police:1,main:2,others:4}[name];assert(category,'Missing category for '+key);categories[i]=category;counts[name]++;
}
fs.closeSync(fd);const ch=Buffer.alloc(64);ch.write('VCT1');ch.writeUInt32LE(1,4);ch.writeUInt32LE(64,8);ch.writeUInt32LE(count,12);h.copy(ch,16,16,32);ch.writeUInt32LE(h.readUInt32LE(36),32);ch.writeUInt32LE(crc(categories),36);ch.writeUInt32LE(version,40);ch.writeUInt32LE(80,44);
fs.writeFileSync(out+'.partial',Buffer.concat([ch,categories]));fs.renameSync(out+'.partial',out);console.log(JSON.stringify({file:out,entries:count,counts}));
