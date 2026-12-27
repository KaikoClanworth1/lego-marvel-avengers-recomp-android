#!/bin/bash
# Rebuilds the recompiler and translates the game again (unchanged output files keep their date)
. ./env.sh; "$CXX" -std=c++20 -O2 -w -I"$CS/include" recomp/recomp.cpp -o build/recomp.exe || exit 1; build/recomp.exe "$GAME" build/gen > build/odd.txt; cut -c1-300 build/odd.txt
