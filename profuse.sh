#!/bin/bash
# After playing with build/bootp.exe (prof.sh): build/ph/city.profraw -> build/city.profdata for build.sh arm
. ./env.sh; "/c/Program Files/LLVM/bin/llvm-profdata.exe" merge --text build/ph/city.profraw -o build/ph/city.txt && python profconv.py build/ph/city.txt build/ph/city2.txt && "$AP/NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-profdata.exe" merge build/ph/city2.txt -o build/city.profdata; rm -f build/ph/city.txt build/ph/city2.txt; ls -la build/city.profdata | cut -c20-
