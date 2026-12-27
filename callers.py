# callers.py RVA... : functions that call an address
import sys,re,bisect,numpy as np
from xref import *
R=sorted(int(x,16) for x in re.findall(r'^void f_([0-9a-f]+)\(Ctx&\);',open('build/gen/table.cpp').read(),re.M))
F=lambda a:hex(R[bisect.bisect_right(R,a)-1])
_,vs,va,rs,ro=S[0]; a=np.frombuffer(d[ro:ro+rs],dtype=np.uint8).astype(np.int64); v=a[1:-3]|a[2:-2]<<8|a[3:-1]<<16|a[4:]<<24; v=np.where(v>=1<<31,v-(1<<32),v); r=np.arange(len(v))+va; ok=(a[:-4]==0xe8)|(a[:-4]==0xe9)
for t in sys.argv[1:]:
    q=[int(x) for x in r[ok&(v+r+5==int(t,16))]]; print(t,len(q),[(F(x),hex(x)) for x in q][:30])
