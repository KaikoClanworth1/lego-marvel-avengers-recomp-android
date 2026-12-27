#!/bin/bash
# app.sh [extras...]: installs and starts the test app on the phone, muted. e.g. app.sh --ei secs 60 --ei press 30
. ./env.sh; export MSYS_NO_PATHCONV=1; A() { "$ADB" -s $DEV "$@"; }; W=/sdcard/Android/data/dev.recomp.lar/files/work
[ -n "$KEEP" ] || A install -r build/lar.apk 2>&1 | tail -1; A shell am force-stop dev.recomp.lar; A shell am start -n dev.recomp.lar/.Main --ez mute true "$@" | tail -1
