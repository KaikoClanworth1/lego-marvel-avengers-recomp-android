# soak.py NAME MINUTES: while the timed test game runs, notes the phone's temperatures every 20 s; at the end one line per minute with pictures a second, GPU work and heat
import subprocess,time,re,sys,statistics as st
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'; sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
name=sys.argv[1]; end=time.time()+float(sys.argv[2])*60; T=[]
while time.time()<end:
    o=sh("tail -n 1 "+L+" | cut -c1-9; dumpsys thermalservice | grep -A9 'Current temperatures from HAL' | grep -E 'SKIN|AP,|mName=BAT,'; dumpsys thermalservice | grep -m1 'Thermal Status'; pidof dev.recomp.lar"); t=re.search(r'\[\s*([\d.]+)',o); v={m[1]:float(m[0]) for m in re.findall(r'mValue=([\d.]+), mType=\d+, mName=(\w+)',o)}; s=re.search(r'Status: (\d)',o)
    if not re.search(r'^\d+\s*$',o,re.M): print('the game is no longer running'); break
    if t and v: T.append((float(t[1]),v.get('SKIN',0),v.get('AP',0),v.get('BAT',0),int(s[1]) if s else -1))
    time.sleep(20)
log=sh('cat '+L); open('build/ph/soak_%s.log'%name,'w',encoding='utf-8').write(log); open('build/ph/soak_%s.txt'%name,'w').write('\n'.join(' '.join(map(str,x)) for x in T))
G=[(float(t),float(a),int(b),int(c)) for t,a,b,c in re.findall(r'\[\s*([\d.]+)\s+\d+\] graphics: ([\d.]+) ms per frame, (\d+)% busy at (\d+) of',log)]; F=[(float(t),float(f),float(w),int(x)) for t,f,w,x in re.findall(r'\[\s*([\d.]+)\s+\d+\] status: \d+ frames \(([\d.]+)/s, ([\d.]+) ms work per frame, worst (\d+)',log)]
print('%4s %6s %6s %7s %6s %5s %8s %6s %5s %5s %5s'%('min','fps','lowest','gpu ms','MHz','busy','Mcyc/f','cpu ms','skin','chip','state')); av=lambda v: st.mean(v) if v else 0
for m in range(int(max(t for t,*_ in F)//60)+1):
    g=[x for x in G if m*60<=x[0]<m*60+60]; f=[x for x in F if m*60<=x[0]<m*60+60]; h=[x for x in T if m*60<=x[0]<m*60+60]
    if f: print('%4d %6.1f %6.1f %7.1f %6.0f %5.0f %8.2f %6.1f %5.1f %5.1f %5s'%(m,av([x[1] for x in f]),min(x[1] for x in f),av([x[1] for x in g]),av([x[3] for x in g]),av([x[2] for x in g]),av([x[1]*x[3]/1000 for x in g]),av([x[2] for x in f]),av([x[1] for x in h]),av([x[2] for x in h]),max([x[4] for x in h],default='')))
for l in re.findall(r'.*(?:heat step|heat [\d.]+ of|FATAL|memory low).*',log)[:40]: print(l[:120])
