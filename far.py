# Compiles render/far.hlsl into render/far.inc (Windows only; needed only after changing the shader)
import ctypes
d=ctypes.windll.LoadLibrary('d3dcompiler_47.dll'); src=open('render/far.hlsl','rb').read()
def blob(o):
    vt=ctypes.cast(o,ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p)))[0]
    return ctypes.string_at(ctypes.WINFUNCTYPE(ctypes.c_void_p,ctypes.c_void_p)(vt[3])(o),ctypes.WINFUNCTYPE(ctypes.c_size_t,ctypes.c_void_p)(vt[4])(o))
out=''
for e,t in((b'vs',b'vs_5_0'),(b'ps',b'ps_5_0')):
    o=ctypes.c_void_p(); er=ctypes.c_void_p(); r=d.D3DCompile(src,ctypes.c_size_t(len(src)),b'far',None,None,e,t,1<<15,0,ctypes.byref(o),ctypes.byref(er))
    if r: raise SystemExit(blob(er).decode())
    b=blob(o); out+='const u8 far_%s[] = {%s};\n'%(e.decode(),','.join(map(str,b))); print(e,len(b))
open('render/far.inc','w').write(out)
