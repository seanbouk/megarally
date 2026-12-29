"""Compare the real road code with true perspective, from the same cameras (from Windows; needs numpy).
Drives the autopilot round every course on the 68000 harness, takes the scroll values road() made, works
out which pixels are road, and draws the same view properly from the course's own points.

  python tools/road_truth.py OUT.png [build folder in the WSL home] [course:frame ...]
Needs tools/build.sh and harness/build.sh first. Prints, per course, road drawn where there is none and
road missing (a pixel or two a line is rounding), and saves pairs, game above truth: the worst eight, or
the frames asked for.
"""
import os,sys,re,subprocess
import numpy as np
from concurrent.futures import ThreadPoolExecutor
HOME=subprocess.run('wsl -d Ubuntu-24.04 -u dev -- printenv HOME'.split(),capture_output=True,text=True).stdout.strip()
L=(sys.argv[2] if len(sys.argv)>2 else 'megarally-build')
W='//wsl.localhost/Ubuntu-24.04'+HOME+'/'+L+'/gen/'; LW=HOME+'/'+L+'/gen/'
TOOL='wsl -d Ubuntu-24.04 -u dev --'.split()+[HOME+'/ascent-harness/bin/m68kcall']
sym={l.split()[2]:int(l.split()[0],16) for l in open(W+'sub.sym')}
names = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../disc/game/shared.h')).read().split('enum { T_TURN')[1].split('}')[0]
AUTO = names.split(', ').index('T_AUTO') * 2        # where that setting is in val[]
ARG=0x7FFF0
txt=open(W+'courses.h').read()
C=[np.array([[int(v) for v in m.split(',')] for m in re.findall(r'\{(-?\d+(?:,-?\d+){6})\}',b)]) for b in re.findall(r'course\d\[\] = \{(.*?)\};',txt,re.S)]
def run(c):
    calls=['0 @%x=0000%04x !start'%(ARG,c<<4|c%3),'0 @%x=0001 !step'%(sym['val'] + AUTO)]
    for i in range(150):
        calls+=['0 @%x=00000000 !step'%ARG]*(11)+['0 !view','0 !road']
    o=subprocess.run(TOOL+['--load-addr','0x10000','--out','%x:%x'%(sym['lvs']+64,352),'--out','%x:%x'%(sym['lhs']+128,704),'--out','%x:%x'%(sym['rd'],80),LW+'sub.bin',LW+'sub.sym','road'],input='\n'.join(calls)+'\n',capture_output=True,text=True)
    if o.returncode: sys.exit(o.stderr)
    return [r for r,k in zip(o.stdout.strip().split('\n'),calls) if k.endswith('!road')]
s16=lambda h:np.frombuffer(bytes.fromhex(h),'>i2').astype(int)
LN=np.arange(32,208); X=np.arange(320)
def rw(r): return np.where(r==127,256,np.where(r<=46,r-2,44+(r-46)*2))
def game(lv,lh):
    row=(lv+LN)&511; r=rw(row&127); hs=lh[1::2]
    d=((X[None]-hs[:,None])&511)-255.5
    ground=~(((row<4))[:,None]|np.zeros((176,320),bool))
    return np.where(ground,np.where(abs(d)<np.maximum(r,1)[:,None]*1.13,2,1),0)
def truth(co,rd):
    cx,cz,sy,cy,hor,eye=rd[14:20]; yaw=rd[20]; n=len(co)
    seg=((rd[0]&65535)<<16|(rd[1]&65535)); first=((rd[8]&65535)<<16|(rd[9]&65535))
    im=np.zeros((176,320),int); q=[]
    # nearest piece to the camera, then the same 63 the game looks at
    s=lambda v:(v+32768)%65536-32768
    dx=s(co[:,0]-cx)/128;dz=s(co[:,1]-cz)/128
    k0=int(np.argmin(dx**2+dz**2))
    S,Cc=sy/16384,cy/16384
    for j in range(-6,64):
        i=(k0+j)%n; h=(co[i-1,3]+((co[i,3]-co[i-1,3]+32768)%65536-32768)/2)*2*np.pi/65536
        ex,ez=np.cos(h)*5*1.13,-np.sin(h)*5*1.13
        f=lambda x,z:(x*Cc-z*S,x*S+z*Cc)
        q.append((f(dx[i],dz[i]),f(dx[i]-ex,dz[i]-ez),f(dx[i]+ex,dz[i]+ez),(eye-co[i,2])/128))
    H=hor/16
    pr=[]
    P=lambda p,h:(160+256*p[0]/p[1],H+256*h/p[1])
    yy=LN+.5
    M=[];low=1e9                      # highest ground line so far, going along the course
    for c in q:
        if c[0][1]>3: low=min(low,P(c[0],c[3])[1])
        M.append(low)
    if low>1e8: return im
    im[yy>=low]=1
    for n_,(a,b) in enumerate(zip(q,q[1:])):
        # clip to 3m ahead
        if a[0][1]<3 and b[0][1]<3 or min(p[1] for p in a[:3]+b[:3])<1: continue
        pts=[P(a[1],a[3]),P(a[2],a[3]),P(b[2],b[3]),P(b[1],b[3])]
        l=np.full(176,1e9); r=np.full(176,-1e9)
        for (x0,y0),(x1,y1) in zip(pts,pts[1:]+pts[:1]):
            if y0==y1: continue
            t=(yy-y0)/(y1-y0); m=(t>=0)&(t<=1); xx=x0+(x1-x0)*t
            l=np.where(m,np.minimum(l,xx),l); r=np.where(m,np.maximum(r,xx),r)
        if n_>=2: r=np.where(yy>M[n_-2]+.5+(.6 if M[n_-2]<H+12 else 0),-1e9,r)
        im[(X[None]+.5>=l[:,None])&(X[None]+.5<r[:,None])]=2
    return im
import zlib,struct
def png(fn,a):
    raw=b''.join(b'\0'+r.tobytes() for r in a.astype(np.uint8))
    ch=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(fn,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',a.shape[1],a.shape[0],8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
PAL=np.array([[170,205,235],[70,150,35],[165,135,95]])
worst=[]
with ThreadPoolExecutor(5) as e: R=list(e.map(run,range(5)))
for c,rows in enumerate(R):
    far_=[0,0];bad=[];ex=mi=0;cyc=[]
    for i,r in enumerate(rows):
        cyc.append(int(r.split()[0])); a,b,d=r.split('|',1)[1].split()
        g=game(s16(a),s16(b)); t=truth(C[c],s16(d))
        fake=(g==2)&(t!=2); lost=(t==2)&(g!=2)
        bad.append(fake.sum()); ex+=fake.sum(); mi+=lost.sum(); f_=np.arange(176)<60; far_[0]+=lost[f_].sum(); far_[1]+=(t[f_]==2).sum(); worst.append((int(fake.sum()),c,i,g,t))
    print('course %d: road where there is none %5.0f px a picture, missing %5.0f (top 60 lines %3.0f of %4.0f), frames over 600: %d; %.2fms avg %.2f max'%(c,ex/len(rows),mi/len(rows),far_[0]/len(rows),far_[1]/len(rows),sum(v>600 for v in bad),sum(cyc)/len(cyc)/12500,max(cyc)/12500))
if len(sys.argv)>3: # fixed frames, for before/after
    pick=[next(w for w in worst if w[1:3]==tuple(map(int,s.split(':')))) for s in sys.argv[3:]]
else:
    pick=[]
    for w in sorted(worst,key=lambda w:-w[0]):
        if all(p[1]!=w[1] or abs(p[2]-w[2])>4 for p in pick): pick.append(w)
        if len(pick)==8: break
print(' '.join('%d:%d'%(w[1],w[2]) for w in pick),[w[0] for w in pick])
cell=[np.vstack([PAL[w[3][:110]],np.zeros((3,320,3)),PAL[w[4][:110]],np.full((8,320,3),255)]) for w in pick]
png(sys.argv[1],np.vstack([np.hstack([np.hstack([c,np.full((c.shape[0],6,3),255)]) for c in cell[i:i+4]]) for i in range(0,len(cell),4)]))
