# cost.py ROUNDS "name=hash,hash; name=hash": what each group of draws costs the GPU, by leaving it out and in again in the running test game (pictures look wrong meanwhile)
import subprocess,time,re,sys,statistics as st
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'; sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
X=[('all in','')]+[tuple(x.strip().split('=')) for x in sys.argv[2].split(';')]; R={n:[] for n,_ in X}
try:
    for k in range(int(sys.argv[1])):
        for n,h in (X if k%2==0 else X[::-1]):
            sh('setprop debug.lar.skip "%s"'%h); time.sleep(6.5); n0=int(sh('wc -l < '+L)); time.sleep(10.3); t=sh('tail -n +%d %s'%(n0+1,L))
            R[n]+=[float(a)*int(c)/1000 for a,b,c in re.findall(r'graphics: ([\d.]+) ms per frame, (\d+)% busy at (\d+) of',t)]
finally: sh('setprop debug.lar.skip ""')
b=st.mean(R['all in'])
for n,v in R.items(): print('%-22s %6.2f M cycles per frame (%+.2f, %+.0f%%), spread %.2f, %d readings'%(n,st.mean(v),st.mean(v)-b,(st.mean(v)-b)/b*100,st.stdev(v) if len(v)>1 else 0,len(v)))
