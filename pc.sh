#!/bin/bash
set -o pipefail
# Quick PC rebuild after a change: translate again if the recompiler changed, compile what changed, link build/boot.exe
. ./cores.sh; . ./env.sh; [ recomp/recomp.cpp -nt build/recomp.exe ] && { bash recompile.sh | head -2; bash build.sh; }
j=(); for f in "runtime/win/boot.cpp boot -O1" "runtime/native.cpp native -O2" "render/vkr.cpp vkr -O2" "render/dxbc.cpp dxbc -O2 -fexceptions"; do set -- $f; [ $1 -nt build/$2.o ] && { "$CXX" -std=c++20 -w -fno-strict-aliasing -ffp-contract=off $X86FIX ${@:3} -Iruntime -I"$VK/include" -c $1 -o build/$2.o & j+=($!); }; done; for p in "${j[@]}"; do wait $p || exit 1; done
"$CXX" -fuse-ld=lld build/boot.o build/native.o build/thunk.o build/vkr.o build/dxbc.o "$VK/lib/vulkan-1.lib" build/obj/*.o "$RTLIB" -Wl,/stack:67108864 -Wl,/base:0x7ff700000000 -Wl,/map:build/boot.map -lole32 -lshell32 -luser32 -ladvapi32 -ldxgi -ld3d11 -lws2_32 -o build/boot.exe && echo linked
