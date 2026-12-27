#!/bin/bash
# Pushes the ARM64 build, runs it on the phone without sound or picture, and fetches its log
. ./env.sh; export MSYS_NO_PATHCONV=1; A() { "$ADB" -s $DEV "$@"; }
A shell "mkdir -p $PD/user $PD/work; rm -f $PD/work/shot_* $PD/work/run.log"; [ -n "$KEEP" ] || A push build/lar $PD/lar >/dev/null
A shell "cd $PD && chmod 755 lar && ./lar $PD/game $PD/user $PD/work $* ; echo exit \$?" 2>&1 | tail -4; mkdir -p build/ph; rm -f build/ph/*.bmp; A pull $PD/work/run.log build/ph/run.log 2>&1 | grep -i error; for f in $(A shell "ls $PD/work/shot_* 2>/dev/null" | tr -d '\r'); do A pull $f build/ph/ >/dev/null; done
