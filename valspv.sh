#!/bin/bash
# Checks every converted shader against the official Vulkan 1.1 rules, 10 at a time.
. ./env.sh; export VK; rm -f build/spv.err
ls build/spv/*.spv | nice -n 10 xargs -P 10 -n 60 bash -c 'for f in "$@"; do m=$("$VK/bin/spirv-val.exe" --target-env vulkan1.1 "$f" 2>&1) || echo "$(basename $f): $m" | head -3; done' _ > build/spv.err
echo "shaders $(ls build/spv/*.spv | wc -l), rejected $(grep -c '^[vp]s_' build/spv.err)"; grep -oE 'error: .*' build/spv.err | sed -E "s/'[^']*'/X/g; s/[0-9]+/N/g" | sort | uniq -c | sort -rn | head -12
