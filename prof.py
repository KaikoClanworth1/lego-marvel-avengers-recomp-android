# prof.py SECONDS: samples the busiest threads of my own hidden test game (boot.exe) and names the functions (needs build/boot.map)
import ctypes as C,sys,time,re,bisect,collections,subprocess
from ctypes import wintypes as W
k=C.WinDLL('kernel32',use_last_error=True); PID=int(subprocess.run(['tasklist','/FI','IMAGENAME eq boot.exe','/FO','CSV','/NH'],capture_output=True,text=True).stdout.strip().split('\n')[-1].split('","')[1])
class TE(C.Structure): _fields_=[('s',W.DWORD),('u',W.DWORD),('t',W.DWORD),('p',W.DWORD),('b',C.c_long),('d',C.c_long),('f',W.DWORD)]
k.CreateToolhelp32Snapshot.restype=C.c_void_p; k.OpenThread.restype=C.c_void_p
for f in ('SuspendThread','ResumeThread','GetThreadContext','GetThreadTimes','Thread32First','Thread32Next'): getattr(k,f).argtypes=[C.c_void_p]+([C.c_void_p] if f in('GetThreadContext','Thread32First','Thread32Next') else [C.c_void_p]*4 if f=='GetThreadTimes' else [])
def threads():
    r=[]
    for pid in {PID}|{int(l.split('","')[1]) for l in subprocess.run(['tasklist','/FI','IMAGENAME eq boot.exe','/FO','CSV','/NH'],capture_output=True,text=True).stdout.strip().split('\n') if '","' in l}:
        s=k.CreateToolhelp32Snapshot(4,0); e=TE(); e.s=C.sizeof(e); ok=k.Thread32First(s,C.byref(e))
        while ok:
            if e.p==pid: r.append(e.t)
            ok=k.Thread32Next(s,C.byref(e))
    return r
H={t:k.OpenThread(0x5A,False,t) for t in threads()}
def cpu(h):
    a=[C.c_ulonglong() for _ in range(4)]; k.GetThreadTimes(h,*[C.byref(x) for x in a]); return a[2].value+a[3].value
A={t:cpu(h) for t,h in H.items() if h}; time.sleep(2); B={t:cpu(H[t])-A[t] for t in A}; top=sorted(B,key=B.get,reverse=True)[:int(sys.argv[2]) if len(sys.argv)>2 else 3]
print({t:'%.0f%%'%(B[t]/2e5) for t in top})
PREF=0x7ff700000000
def base(pid):
    ps=C.WinDLL('psapi'); k.OpenProcess.restype=C.c_void_p; h=k.OpenProcess(0x410,False,pid); a=(C.c_void_p*4)(); n=W.DWORD()
    ps.EnumProcessModules.argtypes=[C.c_void_p,C.c_void_p,W.DWORD,C.c_void_p]; ps.EnumProcessModules(h,a,C.sizeof(a),C.byref(n)); return a[0]
class _T(C.Structure): _fields_=[('s',W.DWORD),('u',W.DWORD),('t',W.DWORD),('p',W.DWORD),('b',C.c_long),('d',C.c_long),('f',W.DWORD)]
k.GetProcessIdOfThread.argtypes=[C.c_void_p]; PID=k.GetProcessIdOfThread(H[top[0]]); BASE=base(PID); print('pid',PID,'base',hex(BASE or 0))
M=[]
for l in open('build/boot.map',errors='replace'):
    m=re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s',l)
    if m and int(m[2],16)>=PREF: M.append((int(m[2],16)-PREF+BASE,m[1]))
M.sort(); K=[a for a,_ in M]; end=K[-1]+65536
buf=C.create_string_buffer(1232+16); ctx=(C.addressof(buf)+15)&~15; cnt={t:collections.Counter() for t in top}; n=0; T=time.time()+float(sys.argv[1])
while time.time()<T:
    for t in top:
        C.c_uint32.from_address(ctx+0x30).value=0x100001
        if k.SuspendThread(H[t])==0xffffffff: continue
        ok=k.GetThreadContext(H[t],ctx); k.ResumeThread(H[t])
        if ok: ip=C.c_uint64.from_address(ctx+0xf8).value; cnt[t][M[bisect.bisect_right(K,ip)-1][1] if K[0]<=ip<end else 'system']+=1
    n+=1; time.sleep(.0008)
for t in top: s=sum(cnt[t].values()); print('thread',t,s,'samples'); print('  '+'\n  '.join('%5.1f%% %s'%(c*100/s,f[:90]) for f,c in cnt[t].most_common(28)))
