#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
# with-portal-stand-in.sh ENABLE_PIPEWIRE_CAPTURE LAUNCHER RUN.PY PROGRAM CASE...: runs a capture test through RUN.PY,
# which starts a private KWin, PipeWire and ScreenCast portal of its own. Exits with 77 (skipped) where the capture
# backend is not built or one of these is missing.
skip() {
	echo "needs $1"
	exit 77
}
case $1 in ON|on|1|TRUE|true|YES|yes) ;; *) skip "ENABLE_PIPEWIRE_CAPTURE" ;; esac
for tool in python3 cc pkg-config kwin_wayland kscreen-doctor dbus-daemon pipewire wireplumber; do
	command -v "$tool" >/dev/null || skip "$tool"
done
python3 -c 'import gi' 2>/dev/null || skip "python3-gi"
pkg-config --exists libpipewire-0.3 || skip "the PipeWire headers"
DARLING=$2
export DARLING
shift 2
# The guest must find the media daemon of the test, not the one of this session.
unset PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR
exec python3 "$@"
