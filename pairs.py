# pairs.py ROUNDS "name|extras; name|extras; ...": switches between settings in the running test game, in changing order; GPU cycles per frame, the upscaler's share included
import subprocess,time,re,sys,statistics as st
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'; sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
X=[x.strip().split('|') for x in sys.argv[2].split(';')]; R={n:[] for n,_ in X}
for k in range(int(sys.argv[1])):
    for n,e in (X if k%2==0 else X[::-1]):
        sh('am start -n dev.recomp.lar/.Main '+e); time.sleep(3); n0=int(sh('wc -l < '+L)); time.sleep(9.5); t=sh('tail -n +%d %s'%(n0+1,L)); f=[float(x) for x in re.findall(r'\(([\d.]+)/s',t)]
        R[n]+=[(float(a)*int(c)/1000,int(b)*int(c)/100,f[-1] if f else 0) for a,b,c in re.findall(r'graphics: ([\d.]+) ms per frame, (\d+)% busy at (\d+) of',t)]
for n,v in R.items(): c=[x[0] for x in v]; print('%-20s %6.2f M cycles per frame, spread %.2f, load %4.0f MHz (%2.0f%% of 1200), %.1f fps, %d readings'%(n,st.mean(c),st.stdev(c) if len(c)>1 else 0,st.mean(x[1] for x in v),st.mean(x[1] for x in v)/12,st.mean(x[2] for x in v),len(v)))
