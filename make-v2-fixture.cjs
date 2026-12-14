// Synthetic payload fixture: exercises VNF2 without reading the release pack.
const fs=require('fs');
const root=require('./config.cjs').buildDir;fs.mkdirSync(root,{recursive:true});
const hash=b=>{let h=14695981039346656037n;for(const v of b)h=BigInt.asUintN(64,(h^BigInt(v))*1099511628211n);return h;};
function crc(b){let c=0xffffffff;for(const v of b){c^=v;for(let j=0;j<8;j++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;}
const old=Buffer.alloc(2048,0x31),seek=Buffer.alloc(8);seek.writeUInt32LE(48000,4);
const replacement=Buffer.alloc(2048,0x41),newseek=Buffer.alloc(8);newseek.writeUInt32LE(96000,4);
const file=Buffer.alloc(32768+160),ix=file.subarray(32768,32848);
file.write('VNF1');file.writeUInt32LE(2,4);file.writeUInt32LE(16384,8);file.writeUInt32LE(80,12);
file.writeBigUInt64LE(BigInt(file.length),16);file.writeBigUInt64LE(32768n,24);file.writeUInt32LE(2,32);
ix.writeBigUInt64LE(hash(old),0);ix.writeBigUInt64LE(hash(seek),8);ix.writeBigUInt64LE(96000n,16);
ix.writeBigUInt64LE(16384n,24);ix.writeBigUInt64LE(18432n,32);
for(const [o,v]of [[40,2048],[44,8],[48,2048],[52,8],[56,0x1234],[60,48000]])ix.writeUInt32LE(v,o);
ix.writeBigUInt64LE(hash(replacement),64);ix.writeBigUInt64LE(hash(newseek),72);
ix.copy(file,32848);file.writeUInt32LE(0x1235,32848+56);
file.writeUInt32LE(crc(file.subarray(32768)),36);replacement.copy(file,16384);newseek.copy(file,18432);
fs.writeFileSync(root+'/v2-fixture.pack',file);fs.writeFileSync(root+'/v2-fixture.pack.original',Buffer.concat([old,seek]));

// VNF1 synthetic fixture, independent from any user pack.
const v1=Buffer.from(file);v1.writeUInt32LE(1,4);old.copy(v1,20480);seek.copy(v1,22528);
for(const at of [32768,32848]){v1.writeBigUInt64LE(20480n,at+8);v1.writeBigUInt64LE(22528n,at+16);}
v1.writeUInt32LE(crc(v1.subarray(32768)),36);fs.writeFileSync(root+'/v1-fixture.pack',v1);
