#!/bin/bash
# build.sh <guest-cc.sh> <arch> <outdir>: builds XpcEnv.app with the service bundle inside
set -eu
cc=$1; arch=$2; out=$3; here=$(dirname "$0")
app=$out/XpcEnv-$arch.app
mkdir -p $app/Contents/MacOS $app/Contents/XPCServices/service.xpc/Contents/MacOS
cp $here/app-Info.plist $app/Contents/Info.plist
cp $here/service-Info.plist $app/Contents/XPCServices/service.xpc/Contents/Info.plist
$cc -a $arch -o $app/Contents/MacOS/app $here/app.c
$cc -a $arch -o $app/Contents/XPCServices/service.xpc/Contents/MacOS/service $here/service.c
