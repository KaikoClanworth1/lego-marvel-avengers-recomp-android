#!/bin/bash
# Compiles render/sgsr1.vert/.frag (Qualcomm's upscaler) into render/sgsr1.inc; needed only after changing them
. ./env.sh; G="$AP/NDK/shader-tools/windows-x86_64/glslc.exe"; for k in vert frag; do "$G" --target-env=vulkan1.1 -O -mfmt=num render/sgsr1.$k -o build/sgsr1.$k.num || exit 1; echo "const u32 sgsr_$k[] = {$(cat build/sgsr1.$k.num)};"; done > render/sgsr1.inc; rm build/sgsr1.*.num
