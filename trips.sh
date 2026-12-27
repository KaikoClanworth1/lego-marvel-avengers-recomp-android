#!/bin/bash
# trips.sh NAME=cfg ...: for each set of game settings, travels to the city at 720p without heat control and notes the GPU work per frame and a picture
. ./env.sh; export MSYS_NO_PATHCONV=1; W=/sdcard/Android/data/dev.recomp.lar/files/work
for x in "$@"; do n=${x%%=*}; c=${x#*=}; KEEP=1 bash gstart.sh 700 --ez fill true --ez cool false --ei fps 60 --ei rate 0 --ei res 720 --ez sharp true --es cfg "$c" >/dev/null 2>&1; cp build/ph/cityroute.txt build/pv/pad.txt; "$ADB" -s $DEV push build/pv/pad.txt $W/pad.txt >/dev/null; sleep 348
  "$ADB" -s $DEV shell "grep -E 'graphics:' $W/run.log | tail -5; grep -E 'status:' $W/run.log | tail -1" | tr -d '\r' | python -c "
import sys,re
t=sys.stdin.read(); g=[float(a)*int(c)/1000 for a,b,c in re.findall(r'graphics: ([\d.]+) ms per frame, (\d+)% busy at (\d+) of',t)]; f=re.findall(r'\(([\d.]+)/s.*?([\d.]+) draws ([\d.]+) passes',t)
print('$n: %.2f M cycles per frame (%s), fps/draws/passes %s'%(sum(g)/len(g),' '.join('%.2f'%x for x in g),f))"
  "$ADB" -s $DEV exec-out screencap -p > build/ph/trip_$n.raw; "$ADB" -s $DEV shell am force-stop dev.recomp.lar; sleep 45; done
