const {YM2612,patchWrites,noteWrites}=require('../fm/ym2612.js'),fs=require('fs');
let s=7;const R=n=>(s=(s*1103515245+12345)&0x7fffffff,(s>>8)%n);
if(process.argv[2]==='gen'){let o=[];for(let t=0;t<120;t++){const ch=R(6);const p={alg:t%8,fb:R(8),ams:R(4),pms:t%3?0:R(8),op:[0,1,2,3].map(()=>({mul:R(16),dt:R(8),tl:R(50),ks:R(4),ar:R(4)?10+R(22):R(32),am:R(2),dr:R(32),sr:R(32),rr:R(16),sl:R(16),ssg:t%4==3?8+R(8):0}))};
 if(t%5==0)o.push('w 0 34 '+(t%2?8+R(8):0));
 for(const w of patchWrites(p,ch).concat(noteWrites(24+R(80),ch)))o.push('w '+w.join(' '));
 o.push('w 0 40 '+(0xF0|(ch>2?ch+1:ch)),'r '+(500+R(1500))+' 0 0','w 0 40 '+(ch>2?ch+1:ch),'r '+R(900)+' 0 0');}
 fs.writeFileSync('build/ymcmd.txt',o.join('\n')+'\n');}
else{const y=new YM2612();for(let p=0;p<2;p++)for(let c=0;c<3;c++)y.write(p,0xB4+c,0xC0);
 const ref=fs.readFileSync('build/ymref.txt','utf8').trim().split('\n');let i=0,bad=0,first;
 for(const l of fs.readFileSync('build/ymcmd.txt','utf8').trim().split('\n')){const[k,a,b,c]=l.split(' ');if(k==='w')y.write(+a,+b,+c);else for(let n=+a;n--;i++){y.step();if(ref[i]!==y.l+' '+y.r){bad++;first??=[i,l,ref[i],y.l+' '+y.r];}}}
 console.log('FM chip: samples',i,'different',bad,first||'');}
