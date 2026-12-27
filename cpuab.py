# cpuab.py ROUNDS SECS "name|extras; ...": for each setting, after SECS: chip temperatures by part, processor speeds used, pictures a second
import subprocess,time,re,sys,statistics as st
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'; sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
TIS='for p in 0 6; do sed "s/^/$p /" /sys/devices/system/cpu/cpu$p/cpufreq/stats/time_in_state; done'
def tis(): return {(a,int(b)):int(c) for a,b,c in re.findall(r'^(\d) (\d+) (\d+)',sh(TIS),re.M)}
X=[x.strip().split('|') for x in sys.argv[3].split(';')]; S=float(sys.argv[2])
for k in range(int(sys.argv[1])):
    for n,e in (X if k%2==0 else X[::-1]):
        sh('am start -n dev.recomp.lar/.Main '+e); time.sleep(S-20); a=tis(); n0=int(sh('wc -l < '+L)); p=sh('p=$(pidof dev.recomp.lar); cat /proc/$p/stat | cut -d" " -f14,15').split(); t0=time.time(); time.sleep(20); b=tis(); q=sh('p=$(pidof dev.recomp.lar); cat /proc/$p/stat | cut -d" " -f14,15').split(); dt=time.time()-t0
        z=dict(re.findall(r'^(\S+) (-?\d+)$',sh('for z in /sys/class/thermal/thermal_zone*; do echo "$(cat $z/type) $(cat $z/temp)"; done'),re.M)); av=lambda pre: st.mean(int(v)/1000 for k2,v in z.items() if k2.startswith(pre))
        th=sh("dumpsys thermalservice | grep -A9 'Current temperatures from HAL' | grep -E 'SKIN'"); skin=float(re.search(r'mValue=([\d.]+)',th)[1]); t=sh('tail -n +%d %s'%(n0+1,L)); f=[float(x) for x in re.findall(r'\(([\d.]+)/s',t)]; w=[float(x) for x in re.findall(r'/s, ([\d.]+) ms work',t)]
        d={c:{f:b[(c,f)]-a[(c,f)] for (c2,f) in a if c2==c} for c in '06'}; mhz={c:sum(f*v for f,v in d[c].items())/max(1,sum(d[c].values()))/1000 for c in d}
        print('%-14s cpu %.1f gpu %.1f skin %.1f C | cores %.2f | work %.1f ms | fps %.1f (lowest %.1f) | avg MHz small %4.0f big %4.0f'%(n,av('cpu-'),av('gpuss'),skin,(int(q[0])+int(q[1])-int(p[0])-int(p[1]))/100/dt,st.mean(w) if w else 0,st.mean(f) if f else 0,min(f) if f else 0,mhz['0'],mhz['6']),flush=True)
