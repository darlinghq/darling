#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The thin Carbon umbrella: one dylib at Carbon's own path that re-exports HIToolbox (the only part of Carbon that AppKit and the first window link).
# The other parts of Darling's Carbon (CarbonSound, CommonPanels, Help, ImageCapture, Ink, NavigationServices, OpenScripting, Print, SecurityHI,
# SpeechRecognition) are not built and nothing links them; a part that something links later needs a library of its own and a re-export here.
# usage: carbon.sh LIBDIR   (LIBDIR has HIToolbox.framework; gets Carbon.framework)
set -eu
L=${1:?lib dir}; HERE="$(cd "$(dirname "$0")" && pwd)"; FW="$L/Carbon.framework"; B=$(mktemp -d)
HT="$L/HIToolbox.framework/Versions/A/HIToolbox"
echo 'static int carbon_umbrella;' > "$B/c.c"
mkdir -p "$FW/Versions/A"
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib -install_name /System/Library/Frameworks/Carbon.framework/Versions/A/Carbon \
  -current_version 158 -compatibility_version 2 "$B/c.c" -Wl,-reexport_library,"$HT" \
  "$(dirname "$HERE")/libsystem/libSystem.tbd" -o "$FW/Versions/A/Carbon"
ln -sfn A "$FW/Versions/Current"; ln -sfn Versions/Current/Carbon "$FW/Carbon"
rm -rf "$B"; echo "built $FW"
