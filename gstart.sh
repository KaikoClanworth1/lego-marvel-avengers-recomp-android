#!/bin/bash
# gstart.sh SECS [extras]: starts a timed, muted run on the phone that gp.py can steer
. ./env.sh; export MSYS_NO_PATHCONV=1; S=$1; shift; W=/sdcard/Android/data/dev.recomp.lar/files/work; echo '# go' > build/pv/pad.txt
"$ADB" -s $DEV shell am force-stop dev.recomp.lar; "$ADB" -s $DEV push build/pv/pad.txt $W/pad.txt >/dev/null; python -c "import time;print(time.time())" > build/pv/t0; KEEP=$KEEP ./app.sh --ei secs $S "$@"
