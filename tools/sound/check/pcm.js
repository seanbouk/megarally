const {PCM}=require('../engine/pcm.js'),fs=require('fs');const p=new PCM();let q=5;const R=n=>(q=(q*1103515245+12345)&0x7fffffff,(q>>8)%n);
for(let i=0;i<65536;i++)p.ram[i]=R(200)?R(255):255;let s='';for(let i=0;i<8;i++){const st=R(256),ls=R(65536),fd=R(12000),e=R(256),pan=R(256);p.play(i,st,ls);Object.assign(p.v[i],{fd,env:e,pan});s+=[st,ls,fd,e,pan].join(' ')+'\n';}
if(process.argv[2]==='gen'){fs.writeFileSync('build/pcmram.bin',p.ram);fs.writeFileSync('build/pcmcmd.txt',s);}
else{const ref=fs.readFileSync('build/pcmref.txt','utf8').trim().split('\n');let bad=0;for(const l of ref){p.step();if(l!==p.l+' '+p.r)bad++;}console.log('sample chip: samples',ref.length,'different',bad);}
