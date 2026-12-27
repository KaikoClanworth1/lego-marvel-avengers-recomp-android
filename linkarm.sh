#!/bin/bash
# Builds the Android host around the recompiled ARM64 objects. lar = command-line test program
. ./cores.sh; . ./env.sh; F="$AFL -O2 -D_strnicmp=strncasecmp -D_stricmp=strcasecmp"
for f in runtime/android/{kernel,user,audio,host,main,jni}.cpp render/{vkr,dxbc}.cpp runtime/native.cpp; do o=build/a_$(basename $f .cpp).o; x=; [ $f = render/dxbc.cpp ] && x=-fexceptions; [ $o -nt $f ] && [ $o -nt runtime/android/host.h ] && [ $o -nt render/vkr.h ] && [ $o -nt render/dxbc.h ] && [ $o -nt runtime/android/unaligned.h ] || "$ACXX" $F $x -c $f -o $o & done; wait
# Custom graphics drivers: the loader (third_party/libadrenotools, BSD 2-Clause) is part of the game library; its hooks are small libraries of their own in the app
AD=third_party/libadrenotools; ADF="--target=aarch64-linux-android30 -O2 -w -fPIC -I$AD/include -I$AD -I$AD/lib/linkernsbypass -I$AD/src/hook"
for f in $AD/src/driver.cpp $AD/lib/linkernsbypass/android_linker_ns.cpp $AD/lib/linkernsbypass/elf_soname_patcher.cpp $AD/src/hook/hook_impl.cpp; do o=build/ad_$(basename $f .cpp).o; x=; [ $(basename $f) = hook_impl.cpp ] && x=-fvisibility=hidden; [ $o -nt $f ] || "$ACXX" $ADF -std=c++20 $x -c $f -o $o || exit 1; done
for h in main_hook file_redirect_hook gsl_alloc_hook; do [ build/ad_$h.o -nt $AD/src/hook/$h.c ] || "$ACXX" $ADF -x c -c $AD/src/hook/$h.c -o build/ad_$h.o || exit 1; done
ADO="build/ad_driver.o build/ad_android_linker_ns.o build/ad_elf_soname_patcher.o"
for f in build/gen/*.cpp; do [ build/oba/$(basename $f .cpp).o -nt $f ] || { echo "OLD GAME CODE: $f, run build.sh arm first"; exit 1; }; done
ls build/oba/*.o > build/oba.rsp; "$ACXX" --target=aarch64-linux-android30 -static-libstdc++ -fuse-ld=lld -Wl,--gc-sections build/a_{native,kernel,user,audio,host,main,vkr,dxbc}.o $ADO @build/oba.rsp -lvulkan -laaudio -landroid -llog -ldl -lm -o build/lar

# The test app. It holds code made from your own game copy, so it stays in build/ and is only for your own phone.
[ "$1" = app ] || exit 0
# The PC is shared with other work: wait up to 10 minutes for 12 GB of free memory before the heavy part
free() { awk '/^MemFree/ {print int($2 / 1048576)}' /proc/meminfo; }; for i in $(seq 60); do [ $(free) -ge 12 ] && break; [ $i = 1 ] && echo "waiting for memory, $(free) GB free"; sleep 10; done; [ $(free) -ge 12 ] || { echo "only $(free) GB free, not building now"; exit 1; }
B=build/apk; rm -rf $B; mkdir -p $B/lib/arm64-v8a $B/cls; T="$AP/SDK/build-tools/36.0.0"; PJ="$AP/SDK/platforms/android-36/android.jar"; JB="$AP/OpenJDK/bin"; export JAVA_HOME="$AP/OpenJDK"; mkdir -p build/libs/aar; unzip -qo build/libs/zstd-jni-1.5.7-6.aar classes.jar jni/arm64-v8a/* -d build/libs/aar; cp build/libs/aar/jni/arm64-v8a/*.so $B/lib/arm64-v8a/; LIBS=$(ls build/libs/*.jar | tr "\n" ";")   # Steam login libraries, see getlibs.py
mkdir -p $B/assets; cp render/sgsr1-LICENSE.txt $B/assets/; [ -f build/recipes.bin ] && cp build/recipes.bin $B/assets/   # which pipelines the game needs, learned in test runs on this PC
echo '{ global: Java_*; local: *; };' > build/exports.txt
"$ACXX" --target=aarch64-linux-android30 -shared -Wl,-z,defs -static-libstdc++ -fuse-ld=lld -Wl,--gc-sections -Wl,-Bsymbolic -Wl,--version-script=build/exports.txt -Wl,-z,max-page-size=16384 -Wl,-s -Wl,-Map=build/lar.map build/a_{native,kernel,user,audio,host,jni,vkr,dxbc}.o $ADO @build/oba.rsp -lvulkan -laaudio -landroid -llog -ldl -lm -o $B/lib/arm64-v8a/liblar.so || exit 1
HL="--target=aarch64-linux-android30 -shared -static-libstdc++ -fuse-ld=lld -Wl,-z,max-page-size=16384 -Wl,-s -Wl,--exclude-libs,ALL"; "$ACXX" $HL build/ad_hook_impl.o build/ad_android_linker_ns.o build/ad_elf_soname_patcher.o -llog -ldl -landroid -o $B/lib/arm64-v8a/libhook_impl.so || exit 1
for h in main_hook file_redirect_hook gsl_alloc_hook; do "$ACXX" $HL -Wl,-z,global build/ad_$h.o -L$B/lib/arm64-v8a -lhook_impl -o $B/lib/arm64-v8a/lib$h.so || exit 1; done; cp $AD/LICENSE $B/assets/libadrenotools-LICENSE.txt; cp $AD/lib/linkernsbypass/LICENSE $B/assets/liblinkernsbypass-LICENSE.txt
MSYS2_ARG_CONV_EXCL="*" "$JB/javac.exe" -encoding UTF-8 -nowarn --release 17 -cp "$LIBS$PJ" -d $B/cls app/src/*.java 2>&1 | grep -v warning; "$JB/java.exe" -Xmx2g -cp "$T/lib/d8.jar" com.android.tools.r8.R8 --release --min-api 30 --lib "$PJ" --pg-conf app/keep.txt --output $B/dex.zip $B/cls/dev/recomp/lar/*.class build/libs/*.jar build/libs/aar/classes.jar > build/r8.txt 2>&1 || { tail -20 build/r8.txt; exit 1; }; python -c "import zipfile; z = zipfile.ZipFile('$B/dex.zip'); [z.extract(n, '$B') for n in z.namelist() if n.endswith('.dex') or n.startswith(('META-INF/services/', 'okhttp3/'))]"; rm $B/dex.zip   # library notes, signatures and unused tables stay out
python appicon.py $B/res || exit 1; "$T/aapt2.exe" compile --dir $B/res -o $B/res.zip || exit 1
"$T/aapt2.exe" link -I "$PJ" --manifest app/AndroidManifest.xml -o $B/a.apk $B/res.zip && rm -r $B/res.zip $B/res && (cd $B && "$JB/jar.exe" uf0 a.apk $(ls | grep -vE "^(a.apk|cls)$")) || exit 1
[ -f build/test.keystore ] || "$JB/keytool.exe" -genkeypair -keystore build/test.keystore -storepass android -alias t -keyalg RSA -keysize 2048 -validity 9999 -dname CN=test
"$T/zipalign.exe" -f -P 16 4 $B/a.apk build/lar.apk && "$JB/java.exe" -jar "$T/lib/apksigner.jar" sign --ks build/test.keystore --ks-pass pass:android build/lar.apk; rm -rf $B; ls -la build/lar.apk | cut -c20-
