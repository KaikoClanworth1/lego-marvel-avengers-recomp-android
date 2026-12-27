# Reads the draw lists and depth pictures a test run left in build/dr (LAR_DRAWS): how much of the city's geometry can never be seen
import glob,struct,numpy as np,collections,sys
for f in sorted(glob.glob('build/dr/draws*.txt')):
    n=f[f.index('draws')+5:-4]
    if int(n)<0: continue
    try: b=open('build/dr/depth%s.raw'%n,'rb').read()
    except OSError: continue
    w,h=struct.unpack_from('<2I',b); D=np.frombuffer(b,np.float32,w*h,8).reshape(h,w)
    L=[l.split() for l in open(f)]; f0=max(int(l[0]) for l in L); L=[l for l in L if int(l[0])==f0]
    T=16; H,W=(h+T-1)//T,(w+T-1)//T; Z=np.ones((H,W),np.float32)
    for y in range(H):
        for x in range(W): Z[y,x]=D[y*T:y*T+T,x*T:x*T+T].max()
    P=collections.defaultdict(list)
    for l in L: P[(int(l[1]),int(l[2]))].append(l)
    print('spot',n,'%dx%d'%(w,h),'sky %.0f%%'%(100*(D==1).mean()))
    for (p,nrt),Q in P.items():
        tot=sum(int(l[5]) for l in Q)
        if tot<15000: continue
        S=collections.Counter(); K=collections.Counter()
        for l in Q:
            i=int(l[5]); k=int(l[6]); r=[float(x) for x in l[7:13]]; vp=[float(x) for x in l[13:17]]
            if k<0: c='unknown place' if k==-2 else 'box not ready'
            elif k==0: c='no matrix'
            elif k==3: c='outside view'
            elif k==2: c='near camera'
            else:
                x0,x1=(max(r[0],-1)+1)/2*vp[2],(min(r[2],1)+1)/2*vp[2]; y0,y1=(1-min(r[3],1))/2*vp[3],(1-max(r[1],-1))/2*vp[3]
                sz=max((r[2]-r[0])*vp[2]/2,(r[3]-r[1])*vp[3]/2); c='visible'
                if nrt>=2:
                    a=Z[int(y0)//T:int(min(y1,h-1))//T+1,int(x0)//T:int(min(x1,w-1))//T+1]
                    if a.size and a.max()<r[4]: c='HIDDEN'
                    elif nrt>=2:
                        a=D[int(y0):int(y1)+1,int(x0):int(x1)+1]
                        if a.size and a.max()<r[4]: c='hidden (fine only)'
                if c=='visible': c='tiny <2px' if sz<2 else 'small <6px' if sz<6 else 'visible'
            S[c]+=i; K[c]+=1
        print('  pass %d %s: %d draws %d corners:'%(p,'world' if nrt>=2 else 'shadow' if nrt==0 else 'other%d'%nrt,len(Q),tot),', '.join('%s %.0f%% (%d)'%(c,100*v/tot,K[c]) for c,v in S.most_common()))
