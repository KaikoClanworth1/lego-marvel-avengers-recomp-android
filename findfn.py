# findfn.py RVA... : start of the function that contains an address
import re,bisect,sys
R=sorted(int(x,16) for x in re.findall(r'^void f_([0-9a-f]+)\(Ctx&\);',open('build/gen/table.cpp').read(),re.M))
for a in sys.argv[1:]: a=int(a,16); print(hex(a),hex(R[bisect.bisect_right(R,a)-1]))
