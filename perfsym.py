# perfsym.py: names the functions in build/ph/samples.txt (simpleperf report-sample of the phone app) with build/lar.map
import re,bisect,collections,sys
syms=[]
for l in open('build/lar.map',errors='replace'):
    m=re.match(r'\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\d+ {17}(\S.*)',l)
    if m and not m[3].startswith('$'): syms.append((int(m[1],16),m[3].strip()))
syms.sort(); A=[s[0] for s in syms]
T=open('build/ph/samples.txt').read().split('sample:\n')[1:]; C=collections.Counter(); TH=collections.Counter()
for s in T:
    t=re.search(r'thread_id: (\d+)',s)[1]; f=re.search(r'\n\s+file: (.*)',s)[1].split('/')[-1]; v=int(re.search(r'vaddr_in_file: (\w+)',s)[1],16); TH[t]+=1
    if f=='liblar.so': i=bisect.bisect_right(A,v)-1; n=syms[i][1] if i>=0 else '?'
    else: n=f+':'+re.search(r'symbol: (.*)',s)[1][:50]
    C[(t,n[:100])]+=1
N=len(T)
for t,_ in TH.most_common(int(sys.argv[1]) if len(sys.argv)>1 else 2):
    print('--- thread',t,'%.1f%% of all samples'%(100*TH[t]/N))
    for (a,n),c in [x for x in C.most_common() if x[0][0]==t][:int(sys.argv[2]) if len(sys.argv)>2 else 40]: print('  %5.2f%% %s'%(100*c/N,n))
