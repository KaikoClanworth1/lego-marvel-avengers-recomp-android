# gp.py WAIT "dt dur BUTTONS [lx ly rx ry]; ..." [name]: steers a timed run on the phone (buttons relative to now), waits, then takes pictures while it waits
import sys,time,os,subprocess,io
from PIL import Image
E=dict(os.environ,MSYS_NO_PATHCONV='1'); env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip()]; W='/sdcard/Android/data/dev.recomp.lar/files/work/'
B=dict(U=1,D=2,L=4,R=8,ST=0x10,SEL=0x20,L3=0x40,R3=0x80,LB=0x100,RB=0x200,A=0x1000,B=0x2000,X=0x4000,Y=0x8000,N=0)
t0=float(open('build/pv/t0').read()); now=time.time()-t0; f=open('build/pv/pad.txt','a')
for c in sys.argv[2].split(';'):
    p=c.split()
    if p: a=now+1.2+float(p[0]); f.write('%.2f %.2f %x %s\n'%(a,a+float(p[1]),sum(B[x] for x in p[2].split('+')),' '.join(p[3:])))
f.close(); subprocess.run(A+['push','build/pv/pad.txt',W+'pad.txt'],capture_output=True,env=E)
end=time.time()+float(sys.argv[1]); P=[]; n=4
for i in range(n):
    time.sleep(max(0,end-time.time())*1.0/(n-i)); r=subprocess.run(A+['exec-out','screencap -p'],capture_output=True,env=E).stdout; r=r[max(0,r.find(b'\x89PNG')):]
    try: P.append(Image.open(io.BytesIO(r)).convert('RGB'))
    except Exception as e: print('no picture',r[:80])
w=900; P=[p.resize((w,p.height*w//p.width)) for p in P]
if P:
    h=max(p.height for p in P); o=Image.new('RGB',(w*2,h*2))
    for i,p in enumerate(P): o.paste(p,(i%2*w,i//2*h))
    o.save('build/pv.jpg',quality=82)
print('t=%.0f'%(time.time()-t0))
