# tapui.py "text" [n]: taps the n-th thing on the phone's screen that shows this text; "?" lists the texts
import subprocess,sys,re
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
def sh(c): return subprocess.run([env['ADB'].strip(),'-s',env['DEV'].strip(),'exec-out',c],capture_output=True).stdout.decode('utf8','replace')
x=sh('uiautomator dump /data/local/tmp/ui.xml >/dev/null 2>&1; cat /data/local/tmp/ui.xml; rm /data/local/tmp/ui.xml'); f=[(t,[int(v) for v in b]) for t,*b in re.findall(r' text="([^"]*)".*?bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"',x)]
if sys.argv[1]=='?': print(' | '.join(t for t,b in f if t))
else:
    m=[b for t,b in f if t==sys.argv[1]]; n=int(sys.argv[2]) if len(sys.argv)>2 else 0
    if n>=len(m): sys.exit('not on the screen: '+sys.argv[1])
    b=m[n]; sh(f'input tap {(b[0]+b[2])//2} {(b[1]+b[3])//2}')
