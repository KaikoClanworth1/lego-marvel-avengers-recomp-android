# sheet.py <count>: contact sheet of captured frames (evenly spaced), then removes the captures it made it from
import glob,sys,os,struct
D=os.environ.get('OUT','build/run'); n=int(sys.argv[1]) if len(sys.argv)>1 else 9
fs=sorted(glob.glob(D+'/shot_*.bmp')); 
if not fs: sys.exit('no frames')
pick=[fs[round(i*(len(fs)-1)/max(1,n-1))] for i in range(min(n,len(fs)))]
import numpy as np, zlib
def rd(p):
    d=open(p,'rb').read(); w,h=struct.unpack_from('<ii',d,18); h=abs(h); return np.frombuffer(d,np.uint8,w*h*4,54).reshape(h,w,4)[:,:,2::-1]
T=[rd(p)[::2,::2] for p in pick]; c=3; r=(len(T)+c-1)//c; H,W=T[0].shape[:2]; S=np.zeros((H*r,W*c,3),np.uint8)
for i,t in enumerate(T): S[i//c*H:i//c*H+t.shape[0],i%c*W:i%c*W+t.shape[1]]=t[:H,:W]; print(os.path.basename(pick[i]),'mean',round(float(t.mean()),1),'colors',len(np.unique(t.reshape(-1,3)[::7],axis=0)))
raw=b''.join(b'\0'+S[y].tobytes() for y in range(S.shape[0])); ch=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open(D+'/sheet.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',S.shape[1],S.shape[0],8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
for f in fs: os.remove(f)
