# compare.py: for every D3D11 reference capture (build/ref) find the closest Vulkan capture (build/run) and measure the difference
import glob,struct,sys,os,zlib,numpy as np
def rd(p):
    d=open(p,'rb').read(); w,h=struct.unpack_from('<ii',d,18); return np.frombuffer(d,np.uint8,w*abs(h)*4,54).reshape(abs(h),w,4)[:,:,2::-1]
def small(a): return a[:720,:1280].reshape(90,8,160,8,3).mean((1,3))
R=sorted(glob.glob('build/ref/shot_*.bmp')); V=sorted(glob.glob('build/run/shot_*.bmp')); sv=np.stack([small(rd(p)) for p in V]); rows=[]
for p in R:
    a=rd(p); m=a.mean()
    if m<2: continue
    e=np.abs(sv-small(a)).mean((1,2,3)); j=int(e.argmin()); b=rd(V[j]); d=np.abs(a.astype(int)-b); rows.append((d.mean(),(d.max(2)<=2).mean()*100,d.max(),p,V[j],m,b.mean()))
rows.sort(key=lambda r:r[0]); print(len(R),'reference,',len(V),'vulkan captures;',len(rows),'non-black compared')
for r in rows: print('diff %.2f  within2 %.1f%%  max %d  %s %s  brightness %.1f/%.1f'%(r[0],r[1],r[2],r[3][-9:-4],r[4][-9:-4],r[5],r[6]))
# pairs sheet: reference left, Vulkan right
pick=[rows[round(i*(len(rows)-1)/9)] for i in range(10)]; S=np.concatenate([np.concatenate([rd(r[3])[::2,::2],rd(r[4])[::2,::2]],1) for r in pick]); S=np.concatenate([S[:1800],S[1800:]],1)
raw=b''.join(b'\0'+S[y].tobytes() for y in range(S.shape[0])); ch=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open('build/run/pairs.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',S.shape[1],S.shape[0],8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
