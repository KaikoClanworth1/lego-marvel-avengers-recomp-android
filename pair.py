# pair.py A B PAIRS: switches quickly between two "rate" values in the running test game; millions of GPU cycles per frame for each, with the spread, so that small differences can be told from noise
import subprocess,time,re,sys,statistics as st
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'; sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
a,b,n=int(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]); R={a:[],b:[]}
for k in range(n):
    for r in ((a,b) if k%2==0 else (b,a)):
        sh('am start -n dev.recomp.lar/.Main --ei rate %d'%r); time.sleep(.6); n0=int(sh('wc -l < '+L)); time.sleep(10.6)
        g=[(float(m[1]),int(m[2])) for m in re.finditer(r'graphics: ([\d.]+) ms per frame, \d+% busy at (\d+) of',sh('tail -n +%d %s'%(n0+1,L)))][1:]
        R[r]+=[x*y/1000 for x,y in g]; open('build/ph/pair.txt','a').write('%d %s\n'%(r,g))
for r in (a,b): v=R[r]; print('rate %d: %.2f M cycles per frame, spread %.2f, %d readings: %s'%(r,st.mean(v),st.stdev(v),len(v),' '.join('%.1f'%x for x in v)))
