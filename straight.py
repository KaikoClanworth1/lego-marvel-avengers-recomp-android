# Finds vertex shaders that hand their first input through as the position, unchanged. Writes only their fingerprints (render/straight.inc).
import struct,sys,glob,os
out=[]
for p in glob.glob(sys.argv[1]+'/vs_*.spv'):
    w=struct.unpack('<%dI'%(os.path.getsize(p)//4),open(p,'rb').read()); i=5; loc={}; pos=set(); d={}; st={}
    while i<len(w):
        n,o=w[i]>>16,w[i]&0xffff; a=w[i+1:i+n]
        if o==71 and a[1]==30: loc[a[0]]=a[2]
        if o==71 and a[1]==11 and a[2]==0: pos.add(a[0])
        if o==61: d[a[1]]=('load',a[2])
        elif o==169: d[a[1]]=('sel',a[3],a[4])
        elif o==62: st.setdefault(a[0],[]).append(a[1])
        i+=n
    if len(pos)!=1: continue
    s=st.get(pos.pop(),[])
    if len(s)!=1: continue
    x=d.get(s[0])
    if not x or x[0]!='sel': continue      # (input, or its red/blue-swapped form when the vertex format asks for it)
    l=d.get(x[2])
    if l and l[0]=='load' and loc.get(l[1])==0: out.append(os.path.basename(p)[3:19])
open('render/straight.inc','w',newline='\n').write(',\n'.join('0x%sull'%h for h in sorted(out))+'\n'); print(len(out),'of',len(glob.glob(sys.argv[1]+'/vs_*.spv')))
