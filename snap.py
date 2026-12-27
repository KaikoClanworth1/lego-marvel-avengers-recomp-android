# snap.py NAME: picture of the phone's screen into build/ph/NAME.jpg
import subprocess,sys,io,os
from PIL import Image
env=dict(l.split('=',1) for l in subprocess.run(['bash','-c','. ./env.sh; echo ADB=$(cygpath -w "$ADB"); echo DEV=$DEV'],capture_output=True,text=True).stdout.split('\n') if '=' in l)
r=subprocess.run([env['ADB'].strip(),'-s',env['DEV'].strip(),'exec-out','screencap -p'],capture_output=True).stdout; p=r.find(b'\x89PNG')
if p<0: sys.exit('no picture: '+repr(r[:80]))
i=Image.open(io.BytesIO(r[p:])).convert('RGB'); w=1260; i.resize((w,i.height*w//i.width)).save('build/ph/%s.jpg'%sys.argv[1],quality=85)
