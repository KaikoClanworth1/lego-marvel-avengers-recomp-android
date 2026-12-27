# getlibs.py: downloads the Steam login libraries from Maven Central into build/libs and checks each against its published checksum
import urllib.request,hashlib,os,sys
from concurrent.futures import ThreadPoolExecutor
os.makedirs('build/libs/pc',exist_ok=True)
M='https://repo1.maven.org/maven2/'
L='''com.google.protobuf:protobuf-java:4.31.1 com.squareup.okhttp3:okhttp-coroutines:5.3.2 com.squareup.okhttp3:okhttp-jvm:5.3.2 com.squareup.okio:okio-jvm:3.16.4 in.dragonbra:javasteam:1.8.0
io.ktor:ktor-client-cio-jvm:3.3.3 io.ktor:ktor-client-core-jvm:3.3.3 io.ktor:ktor-client-websockets-jvm:3.3.3 io.ktor:ktor-events-jvm:3.3.3 io.ktor:ktor-http-cio-jvm:3.3.3 io.ktor:ktor-http-jvm:3.3.3 io.ktor:ktor-io-jvm:3.3.3 io.ktor:ktor-network-jvm:3.3.3 io.ktor:ktor-network-tls-jvm:3.3.3 io.ktor:ktor-serialization-jvm:3.3.3 io.ktor:ktor-sse-jvm:3.3.3 io.ktor:ktor-utils-jvm:3.3.3 io.ktor:ktor-websocket-serialization-jvm:3.3.3 io.ktor:ktor-websockets-jvm:3.3.3
org.apache.commons:commons-lang3:3.20.0 org.jetbrains:annotations:23.0.0 org.jetbrains.kotlin:kotlin-stdlib:2.2.21 org.jetbrains.kotlin:kotlin-stdlib-jdk7:2.2.21 org.jetbrains.kotlin:kotlin-stdlib-jdk8:2.2.21 org.jetbrains.kotlinx:kotlinx-coroutines-core-jvm:1.10.2 org.jetbrains.kotlinx:kotlinx-coroutines-slf4j:1.10.2 org.jetbrains.kotlinx:kotlinx-io-bytestring-jvm:0.8.0 org.jetbrains.kotlinx:kotlinx-io-core-jvm:0.8.0 org.jetbrains.kotlinx:kotlinx-serialization-core-jvm:1.9.0 org.slf4j:slf4j-api:2.0.17 org.bouncycastle:bcprov-jdk18on:1.83
org.tukaani:xz:1.11 com.github.luben:zstd-jni:1.5.7-6:aar com.github.luben:zstd-jni:1.5.7-6:win_amd64'''.split()
def get(u): return urllib.request.urlopen(urllib.request.Request(u,headers={'User-Agent':'library-fetch'}),timeout=60).read()
def one(x):
    g,a,v,k=(x+':').split(':')[:4]; f=f'{a}-{v}.aar' if k=='aar' else f'{a}-{v}-{k}.jar' if k else f'{a}-{v}.jar'; u=M+g.replace('.','/')+f'/{a}/{v}/{f}'; p=('build/libs/pc/' if k=='win_amd64' else 'build/libs/')+f
    d=open(p,'rb').read() if os.path.exists(p) else get(u); alg='sha256'
    try: want=get(u+'.sha256').decode().split()[0]
    except Exception: alg='sha1'; want=get(u+'.sha1').decode().split()[0]
    if hashlib.new(alg,d).hexdigest()!=want: return f'BAD CHECKSUM {f}',0
    open(p,'wb').write(d); return f'ok {alg} {f}',len(d)
R=list(ThreadPoolExecutor(6).map(one,L)); print(len(L),'files',sum(n for _,n in R)/1e6,'MB'); print([r for r,_ in R if not r.startswith('ok')]); print(sum('sha256' in r for r,_ in R),'by sha256, rest sha1')
