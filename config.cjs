const fs=require('fs'),path=require('path');
const filename=process.env.VOICE_CONFIG||path.join(__dirname,'config.local.json');
if(!fs.existsSync(filename))throw Error('Copy config.example.json to config.local.json and configure input paths, or run install-deps.ps1.');
const c=JSON.parse(fs.readFileSync(filename,'utf8'));for(const k of Object.keys(c))if(typeof c[k]==='string')c[k]=path.resolve(__dirname,c[k]);module.exports=c;
