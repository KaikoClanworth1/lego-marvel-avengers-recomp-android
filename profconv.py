# profconv.py IN.txt OUT.txt : turns a PC recording (llvm-profdata merge --text) into one for the phone compiler: Android function names, only functions that ran
import re,sys
L=[l.rstrip('\n') for l in open(sys.argv[1])]; o=[]; i=0; n=0; h=[]
while i<len(L) and (L[i].startswith(':') or L[i].startswith('#') or not L[i]): 
    if L[i].startswith(':'): h.append(L[i])
    i+=1
B=[];b=[]
for l in L[i:]:
    if l.startswith('#'): continue
    if not l:
        if b: B.append(b); b=[]
        continue
    b.append(l)
if b: B.append(b)
for b in B:
    m=re.match(r'\?(f_[0-9a-f]+)@@YAXAEAUCtx@@@Z$',b[0])
    if not m: continue
    c=int(b[2]); v=b[3:3+c]
    if not any(int(x) for x in v): continue
    n+=1; o+=['_Z%d%sR3Ctx'%(len(m[1]),m[1]),b[1],str(c)]+v+['']
open(sys.argv[2],'w',newline='\n').write('\n'.join(h+o)+'\n'); print(n,'functions ran in the city, of',len(B))
