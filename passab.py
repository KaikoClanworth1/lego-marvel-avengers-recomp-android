import subprocess,time,re,sys
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'
sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
for k,r in enumerate(map(int,(sys.argv[1] if len(sys.argv)>1 else "0,16,0,16").split(","))):
    sh('am start -n dev.recomp.lar/.Main --ei rate %d'%r); time.sleep(6); n=len(sh('cat '+L).splitlines()); sh('setprop debug.lar.passes t%d'%(int(time.time())%100000)); time.sleep(6.5)
    T=sh('cat '+L).splitlines()[n:]; P=[(float(m[1]),l) for l in T if (m:=re.search(r'PASS ([\d.]+) ms',l))]; w=[p for p,l in P if l.split('depth[')[0].count('[')>=4 and 'draws 1 ' not in l]; mh=re.findall(r'busy at (\d+) of',' '.join(T))
    print('rate',r,'world pass ms',w,'all passes ms %.1f'%(sum(p for p,l in P)/3),'MHz',mh)
top=sorted(P,reverse=True)[:14]
for p,l in top: print(p,re.sub(r'.*?ms ','',l)[:210])
sh('setprop debug.lar.passes ""; am start -n dev.recomp.lar/.Main --ei rate 0')
