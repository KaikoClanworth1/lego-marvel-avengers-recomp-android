#!/bin/bash
# Compiles build/gen. build/city.profdata (from prof.sh) says which paths the game takes in the city, so the phone build is laid out for those. No argument: PC (build/obj). "arm": phone (build/oba). 8 jobs, at low priority so the PC stays usable.
. ./cores.sh; . ./env.sh
if [ "$1" = arm ]; then O=build/oba; C="$ACXX"; FL="$AFL -O2 -ffunction-sections -Wa,--noexecstack"; [ -f build/city.profdata ] && FL="$FL -fprofile-instr-use=$PWD/build/city.profdata"; else O=build/obj; C="$CXX"; FL="-std=c++20 -O2 -w -fno-strict-aliasing -ffp-contract=off -fno-exceptions $X86FIX -Iruntime $XFL"; fi
O=${OBJ:-$O}; mkdir -p $O; export FL O C
for o in $O/*.o; do [ -f ${GEN:-build/gen}/$(basename $o .o).cpp ] || rm -f $o $o.log; done
ls ${GEN:-build/gen}/*.cpp | nice -n 10 xargs -P 8 -I{} bash -c 'o=$O/$(basename {} .cpp).o; [ $o -nt {} ] && [ $o -nt runtime/x64.h ] && exit 0; "$C" $FL -c {} -o $o 2>$o.log || echo "FAILED {}"'
