#!/bin/bash
# dis.sh <start rva hex> <end rva hex>: show original instructions
. ./env.sh; "/c/Program Files/LLVM/bin/llvm-objdump.exe" -d -M intel --no-show-raw-insn --start-address=$((0x140000000+0x$1)) --stop-address=$((0x140000000+0x$2)) "$GAME" | tail -n +7
