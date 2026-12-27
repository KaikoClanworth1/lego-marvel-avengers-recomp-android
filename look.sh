#!/bin/bash
# look.sh <secs> <every ms> <pictures> [exe]: hidden, muted PC run; build/run/look.jpg shows the last pictures taken
S=G:/claudecache/claude/s/697654665450/scratchpad; rm -rf $S/ud3; rm -f build/run/shot_*.bmp
BOOT=${4:-build/boot.exe} OUT=build/run UD=$S/ud3 bash test.sh --vulkan --secs $1 --press 36 --shot $2; grep -E 'TRAP|CRASH' build/run.log | head -5; grep CPUTIME build/run.log | tail -1 | cut -c1-200
python - $3 <<'P'
import glob,os,sys
from PIL import Image
f=sorted(glob.glob('build/run/shot_*.bmp')); g=f[-int(sys.argv[1]):]; r=(len(g)+2)//3; S=Image.new('RGB',(3*480,r*270))
for i,x in enumerate(g): S.paste(Image.open(x).convert('RGB').resize((480,270)),(i%3*480,i//3*270))
S.save('build/run/look.jpg',quality=82)
for x in f: os.remove(x)
P
