#!/bin/bash
# Starts the test emulator, hidden and silent, on cores 0-7. Run it in the background. $1: folder holding t.avd
. ./cores.sh; . ./env.sh; export ANDROID_AVD_HOME="${1:-$PWD/build/avd}"
exec "$LOCALAPPDATA/Android/Sdk/emulator/emulator.exe" -avd t -port 5570 -no-window -no-audio -no-snapshot -no-boot-anim -no-metrics -gpu swiftshader_indirect
