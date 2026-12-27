# dis.py RVA LEN : disassembly with strings and calls
import sys; from xref import *
a=int(sys.argv[1],16); n=int(sys.argv[2],0); c=d[r2o(a):r2o(a)+n]
import re
for i in md.disasm(c,a):
    x=''; m=re.search(r'rip ([+-]) (0x[0-9a-f]+)',i.op_str)
    if m:
        t=i.address+i.size+int(m[2],16)*(1 if m[1]=='+' else -1); x='; '+hex(t); o=r2o(t)
        if o:
            s=d[o:o+50].split(b'\0')[0]
            if len(s)>3 and all(32<=q<127 for q in s): x+=' "%s"'%s.decode()
            elif 'ss' in i.mnemonic or 'ps' in i.mnemonic: x+=' = %g'%struct.unpack_from('<f',d,o)
    print('%x %s %s %s'%(i.address,i.mnemonic,i.op_str,x))
