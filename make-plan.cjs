// Inputs are inventories exported from an RPF reader, not archive keys or game data.
const fs=require('fs'),assert=require('assert');
const [oldFile,newFile,out]=process.argv.slice(2);if(!out)throw Error('Usage: node make-plan.cjs original-inventory.json mandarin-inventory.json output-plan.json');
if(fs.existsSync(out))throw Error('Output exists');
const a=JSON.parse(fs.readFileSync(oldFile)),b=JSON.parse(fs.readFileSync(newFile));
const key=x=>x.groupHash+'/'+x.nameHash;
function check(xs){assert(Array.isArray(xs));const keys=new Set();for(const x of xs){assert(x.groupHash&&x.nameHash&&!keys.has(key(x)),'Duplicate bank identity');keys.add(key(x));assert(Number.isSafeInteger(x.absoluteOffset)&&x.absoluteOffset>=0);assert(Number.isSafeInteger(x.size)&&x.size>0);assert(/^[0-9a-f]{64}$/.test(x.sha256));}}
check(a);check(b);const nm=new Map(b.map(x=>[key(x),x])),accepted=[],excluded=[];let unchanged=0;
for(const x of a){const y=nm.get(key(x));if(!y){excluded.push({key:key(x),reason:'missing_pair'});continue;}if(x.sha256===y.sha256){unchanged++;continue;}if(!x.hasAwcMagic||!y.hasAwcMagic){excluded.push({key:key(x),reason:'missing_ADAT_header'});continue;}accepted.push({ps5:x,xbox:y});}
fs.writeFileSync(out,JSON.stringify({acceptedCount:accepted.length,unchangedBanks:unchanged,rejectedCount:excluded.length,excluded,accepted},null,2));
console.log('Mapped '+accepted.length+' changed AWC banks. make-pack verifies bytes and converter validates per-stream compatibility.');
