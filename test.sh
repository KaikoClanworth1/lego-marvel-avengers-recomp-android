#!/bin/bash
# Hidden, muted test run. Checks that the real game folder, settings and foreground window were not touched.
. ./cores.sh; . ./env.sh; GD="$(dirname "$GAME")"; AD="$(cygpath -u "$APPDATA")/Warner Bros. Interactive Entertainment/LEGO MARVEL's Avengers"
fp(){ (find "$GD" "$AD" "$GD/../../shadercache/405310" -type f -printf '%p %s %T@\n' | sort | md5sum | cut -c1-12); }
mkdir -p "${OUT:-build/run}"; UD="${UD:-G:/claudecache/claude/s/697654665450/scratchpad/ud}"; mkdir -p "$UD"   # short path: Windows limits paths to 260 characters
export VK_LAYER_PATH="$VK/bin"; A=$(fp); ${BOOT:-build/boot.exe} "$GAME" "${OUT:-build/run}" --user "$UD" "$@" > "${OUT:-build/run}.log" 2>&1; R=$?; B=$(fp)
[ "$A" = "$B" ] && echo "real files untouched ($A)" || echo "!!! REAL FILES CHANGED $A $B"; echo "exit $R"
