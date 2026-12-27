#!/bin/bash
# Light update: new game library into the existing build/lar.apk. Only when nothing in app/ changed; no Java step.
. ./cores.sh; . ./env.sh; set -e; [ -z "$(find app -type f -newer build/lar.apk)" ] || { echo "app/ changed, use linkarm.sh app"; exit 1; }
F="$AFL -O2 -D_strnicmp=strncasecmp -D_stricmp=strcasecmp"
for f in runtime/android/{kernel,user,audio,host,jni}.cpp render/vkr.cpp runtime/native.cpp; do o=build/a_$(basename $f .cpp).o; [ $o -nt $f ] || "$ACXX" $F -c $f -o $o; done
ls build/oba/*.o > build/oba.rsp; echo '{ global: Java_*; local: *; };' > build/exports.txt
"$ACXX" --target=aarch64-linux-android30 -shared -Wl,-z,defs -static-libstdc++ -fuse-ld=lld -Wl,--gc-sections -Wl,-Bsymbolic -Wl,--version-script=build/exports.txt -Wl,-z,max-page-size=16384 -Wl,-s -Wl,-Map=build/lar.map build/a_{native,kernel,user,audio,host,jni,vkr,dxbc}.o @build/oba.rsp -lvulkan -laaudio -landroid -llog -ldl -lm -o build/liblar.so
python - <<'P'
import zipfile
a=zipfile.ZipFile('build/lar.apk'); b=zipfile.ZipFile('build/swap.apk','w'); n=0
for i in a.infolist():
    if i.filename=='lib/arm64-v8a/liblar.so': d=open('build/liblar.so','rb').read(); n+=1
    else: d=a.read(i)
    z=zipfile.ZipInfo(i.filename,i.date_time); z.compress_type=i.compress_type; z.external_attr=i.external_attr; b.writestr(z,d)
b.close(); assert n==1
P
T="$AP/SDK/build-tools/36.0.0"; J="$AP/OpenJDK/bin/java.exe"; "$T/zipalign.exe" -f -P 16 4 build/swap.apk build/swap2.apk; "$J" -jar "$T/lib/apksigner.jar" sign --ks build/test.keystore --ks-pass pass:android build/swap2.apk; "$J" -jar "$T/lib/apksigner.jar" verify build/swap2.apk; mv build/swap2.apk build/lar.apk; rm -f build/swap.apk build/swap2.apk.idsig build/liblar.so; ls -la --time-style=+%T build/lar.apk | cut -c20-
