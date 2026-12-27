# ab.py "name|extras; ...": tries settings one after another in the running test game and prints what each costs
import subprocess,sys,time,re,os
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'
sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
CPU="p=$(pidof dev.recomp.lar); cat /proc/$p/stat | cut -d' ' -f14,15; for c in 0 6; do cat /sys/devices/system/cpu/cpu$c/cpufreq/scaling_cur_freq; done; dumpsys battery | grep -m1 temperature"
H=float(sys.argv[2]) if len(sys.argv)>2 else 11
print('%-22s %5s %8s %7s %9s %8s %8s %6s'%('setting','fps','gpu ms','busy%','gpu MHz','load MHz','game ms','cores'))
for x in sys.argv[1].split(';'):
    n,e=x.strip().split('|'); sh('am start -n dev.recomp.lar/.Main '+e); time.sleep(6.5); a=sh(CPU).split(); n0=len(sh('cat '+L).splitlines()); t=time.time(); time.sleep(H); b=sh(CPU).split(); d=time.time()-t; T='\n'.join(sh('cat '+L).splitlines()[n0:])
    g=[tuple(map(float,m)) for m in re.findall(r'graphics: ([\d.]+) ms per frame, (\d+)% busy at (\d+) of',T)]; s=[tuple(map(float,m)) for m in re.findall(r'\(([\d.]+)/s, ([\d.]+) ms work',T)]
    av=lambda v:sum(v)/max(1,len(v)); print('%-22s %5.1f %8.1f %7.0f %9.0f %8.0f %8.1f %6.2f  %s C, core MHz %s'%(n,av([q[0] for q in s]),av([q[0] for q in g]),av([q[1] for q in g]),av([q[2] for q in g]),av([q[1]*q[2]/100 for q in g]),av([q[1] for q in s]),(int(b[0])+int(b[1])-int(a[0])-int(a[1]))/100/d,int(b[-1])/10,[int(v)//1000 for v in b[2:4]]),flush=True)
