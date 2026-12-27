# xref.py RVA... : finds code that points at an address (rip-relative), prints a few lines around it
import sys,struct,capstone
p="F:/SteamLibrary/steamapps/common/LEGO Marvel's Avengers/LEGOMARVELAvengers_DX11.exe"; d=open(p,'rb').read()
pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; o=pe+24+struct.unpack_from('<H',d,pe+20)[0]
S=[(d[o+40*i:o+40*i+8].rstrip(b'\0').decode(),)+struct.unpack_from('<IIII',d,o+40*i+8) for i in range(n)]
def r2o(r):
    for _,vs,va,rs,ro in S:
        if va<=r<va+max(vs,rs): return r-va+ro
def o2r(x):
    for _,vs,va,rs,ro in S:
        if ro<=x<ro+rs: return x-ro+va
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64)
def refs(t):
    import numpy as np
    _,vs,va,rs,ro=S[0]; b=np.frombuffer(d[ro:ro+rs],dtype=np.uint8).astype(np.int64); v=b[:-3]|b[1:-2]<<8|b[2:-1]<<16|b[3:]<<24; v=np.where(v>=1<<31,v-(1<<32),v); r=np.arange(len(v))+va
    return [int(x) for k in (4,5,6,8) for x in r[v+r+k==t]]
if __name__=='__main__':
    for a in sys.argv[1:]:
        if a[0]=='s': # string
            t=[o2r(m) for m in [d.find(b'\0'+a[1:].encode()+b'\0')+1]][0]
        else: t=int(a,16)
        print(a,'at',hex(t),'refs',[hex(x) for x in refs(t)])
        q=struct.pack('<Q',0x140000000+t); i=d.find(q)
        while i>=0: print('  pointer at',hex(o2r(i) or 0)); i=d.find(q,i+1)
