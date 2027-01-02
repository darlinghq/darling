#!/bin/sh
# Guest test for FeatureFlags.framework; needs a running Darling with the framework installed and the
# build outputs: MODULE_DIR=<build>/swift-overlay-modules/<arch> LIB_DIR=<build>/src/private-frameworks/FeatureFlags sh tests/src/featureflags.sh
# (LIB_DIR holds libswiftFeatureFlags.dylib, the name the module's autolink entry asks for)
set -eu
: "${MODULE_DIR:?set MODULE_DIR to the build's swift-overlay-modules/<arch> directory}"
: "${LIB_DIR:?set LIB_DIR to the framework build directory}"
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
shim="$here/../../src/private-frameworks/FeatureFlags/shim/module.modulemap"
swiftc -O -I "$MODULE_DIR" -Xcc -fmodule-map-file="$shim" -L "$LIB_DIR" -lswiftFeatureFlags -o "$work/featureflags" "$here/featureflags.swift"
"$work/featureflags"
