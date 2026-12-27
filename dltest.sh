#!/bin/bash
# dltest.sh small|full: checks the game download against a pretend Steam server on this PC (full writes 16 GB to build/ and removes it again)
. ./env.sh; CP="$(ls build/libs/*.jar build/libs/pc/*.jar | tr '\n' ';')"; J="$AP/OpenJDK/bin"; mkdir -p build/jt; unzip -qo build/libs/zstd-jni-1.5.7-6.aar classes.jar -d build/jt
"$J/javac.exe" -encoding UTF-8 -nowarn --release 17 --add-modules jdk.httpserver -cp "$CP" -d build/jt app/src/{Qr,Steam,Profile,CloudSync,Achievements,GameDownload}.java tests/{DownloadTest,SteamTest}.java 2>&1 | grep -v Note | cut -c1-240 | head -30
SP=$(reg query 'HKCU\Software\Valve\Steam' //v SteamPath | grep -oiE '[a-z]:/.*' | tr -d '\r'); "$J/java.exe" -Xmx1500m -cp "build/jt;$CP" dev.recomp.lar.DownloadTest $1 build/dltest "$(dirname "$GAME")" "$SP/depotcache" 2>&1 | grep --line-buffered -v SLF4J | cut -c1-300 | head -40
