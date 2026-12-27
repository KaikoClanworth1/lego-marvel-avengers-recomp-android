#!/bin/bash
# Builds build/bootp.exe, a version of the PC test game that counts which paths the game code takes. Its result tunes the phone build (see build.sh arm). Temporary: delete build/objp and build/bootp.exe afterwards.
. ./cores.sh; . ./env.sh; P="-fprofile-instr-generate"; L="/c/Program Files/LLVM/lib/clang/23/lib/windows/clang_rt.profile-x86_64.lib"
XFL="$P" OBJ=build/objp bash build.sh; I="-std=c++20 -w -fno-strict-aliasing -ffp-contract=off $X86FIX -I$VK/include"
"$CXX" $I -O1 -DPROF -c runtime/win/boot.cpp -o build/objp_boot.o; "$CXX" $I -O2 -fno-exceptions -Iruntime $P -c runtime/native.cpp -o build/objp_native.o
"$CXX" -fuse-ld=lld build/objp_boot.o build/objp_native.o build/thunk.o build/vkr.o build/dxbc.o "$VK/lib/vulkan-1.lib" build/objp/*.o "$RTLIB" "$L" -Wl,/stack:67108864 -Wl,/base:0x7ff700000000 -lole32 -lshell32 -luser32 -ladvapi32 -ldxgi -ld3d11 -lws2_32 -o build/bootp.exe 2>&1 | grep -iE "error|undefined" | head; ls -la build/bootp.exe | cut -c20-
