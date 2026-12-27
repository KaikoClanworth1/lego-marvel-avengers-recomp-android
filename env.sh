export CS="$(python -c "import capstone,os;print(os.path.dirname(capstone.__file__).replace(chr(92),'/'))")"
export CAPSTONE_DLL="$CS/lib/capstone.dll"
export GAME="F:/SteamLibrary/steamapps/common/LEGO Marvel's Avengers/LEGOMARVELAvengers_DX11.exe"
export CXX="/c/Program Files/LLVM/bin/clang++.exe"
export RTLIB="/c/Program Files/LLVM/lib/clang/23/lib/windows/clang_rt.builtins-x86_64.lib"
# Clang 23.1.2 x86 bug: this pass turns "mov dl,[rdx]" into movzx and loses the upper register bits. x86 only.
export X86FIX="-mllvm -fixup-byte-word-insts=0"
export VK=G:/claudecache/claude/s/697654665450/scratchpad/vk
# Android tools: the copy inside Unity 6, used read-only
export AP=G:/Programs/Unity/Hub/Editor/6000.5.4f1/Editor/Data/PlaybackEngines/AndroidPlayer
export ACXX="$AP/NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe"
ARCH="-march=armv8.4-a+rcpc"; [ "$OLDARM" ] && ARCH="-march=armv8-a -DOLDARM"   # OLDARM=1: phones from before 2020
export AFL="--target=aarch64-linux-android30 $ARCH -std=c++20 -w -fno-strict-aliasing -ffp-contract=off -fno-exceptions -fPIC -Iruntime -Ithird_party/libadrenotools/include"
export ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" PD=/data/local/tmp/lar
# The phone's address for wireless debugging is private to this PC: it is kept in env.local.sh (not in the repository), as  export DEV=address:port
[ -f env.local.sh ] && . ./env.local.sh
