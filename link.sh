#!/bin/bash
# Builds the Windows test host and links it with the recompiled objects.
. ./cores.sh; . ./env.sh; I="-std=c++20 -O1 -w -fno-strict-aliasing -ffp-contract=off $X86FIX"
"$CXX" $I -c runtime/win/boot.cpp -o build/boot.o && "$CXX" $I -I"$VK/include" -c render/vkr.cpp -o build/vkr.o && "$CXX" $I -O2 -c render/dxbc.cpp -o build/dxbc.o && "$CXX" $I -O2 -Iruntime -c runtime/native.cpp -o build/native.o && "$CXX" -c runtime/win/thunk.S -o build/thunk.o && "$CXX" -fuse-ld=lld build/boot.o build/native.o build/thunk.o build/vkr.o build/dxbc.o "$VK/lib/vulkan-1.lib" build/obj/*.o "$RTLIB" -Wl,/stack:67108864 -Wl,/base:0x7ff700000000 -lole32 -lshell32 -luser32 -ladvapi32 -ldxgi -ld3d11 -lws2_32 -o build/boot.exe
