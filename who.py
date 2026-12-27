# who.py <rva hex>...: which recompiled functions reference a global, and callers of those that write it
import re,glob,sys
from concurrent.futures import ThreadPoolExecutor as P
g=[x.lower() for x in sys.argv[1:]]; fs=sorted(glob.glob('build/gen/g*.cpp')); T={f:open(f).read() for f in fs}
for x in g:
    w=[];r=[]
    for f,s in T.items():
        for m in re.finditer(r'IMG\+0x'+x+r'u',s):
            i=s.rfind('\nvoid f_',0,m.start()); fn=re.match(r'\nvoid (f_\w+)',s[i:i+40]).group(1); l=s[s.rfind('\n',0,m.start())+1:s.find('\n',m.start())]
            (w if re.search(r'S<\w+>\(\(IMG\+0x'+x,l) else r).append((fn,l[:150]))
    print('==',x,'writers',len(w),'readers',len(set(a for a,_ in r)))
    for a in w[:12]: print('  W',a)
    for a in [q for q in r if 'c.r[' in q[1] and '=((u64)' in q[1]][:6]: print('  addr',a)
    for fn in sorted({a for a,_ in w})[:6]:
        c=[]
        for f,s in T.items():
            for m in re.finditer(r'\b'+fn+r'\(c\);',s):
                i=s.rfind('\nvoid f_',0,m.start()); c.append(re.match(r'\nvoid (f_\w+)',s[i:i+40]).group(1))
        print('  callers of',fn,c[:10])
