# passes.py [extras]: times every drawing pass of a few frames on the phone and adds them up by what they draw to
import subprocess,time,re,sys
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
A=[env['ADB'].strip(),'-s',env['DEV'].strip(),'shell']; L='/sdcard/Android/data/dev.recomp.lar/files/work/run.log'
sh=lambda c: subprocess.run(A+[c],capture_output=True,text=True).stdout
if len(sys.argv)>1: sh('am start -n dev.recomp.lar/.Main '+sys.argv[1]); time.sleep(5)
n=len(sh('cat '+L).splitlines()); sh('setprop debug.lar.passes t%d'%(int(time.time())%100000)); time.sleep(6.5); T=sh('cat '+L).splitlines()[n:]; sh('setprop debug.lar.passes ""')
P=[l for l in T if 'PASS' in l or 'busy at' in l]; open('build/ph/passes.txt','w').write('\n'.join(T))
F={}; k=0
for l in P:
    if (m:=re.search(r'PASS ([\d.]+) ms (.*)',l)):
        key=re.sub(r' reads.*','',m[2])[:110]+' | '+' '.join(re.findall(r'ps\w{6}',m[2])[:3]); F.setdefault(key,[]).append(float(m[1]))
    else: print(l[:120])
print('per 3 frames total %.1f ms'%sum(map(sum,F.values())))
for a,v in sorted(F.items(),key=lambda x:-sum(x[1]))[:32]: print('%.2f ms/frame x%d  %s'%(sum(v)/3,len(v),a))
