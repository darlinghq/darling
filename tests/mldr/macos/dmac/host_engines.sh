# SPDX-License-Identifier: GPL-3.0-only
# Sourced by the scripts that run real engines: sets HOST_ARCH and says which guest arches this host has an engine for.
# The black-box side of dmac's engine table: a native guest runs on every host, ppc under Dolphin on both, x86 under FEX
# on arm64 hosts only. Needs REPO.
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
# no_engine ARCH: true when this host has no engine for ARCH; prints the reason for the SKIP line
no_engine() {
	case "$HOST_ARCH:$1" in
	x86_64:arm64|x86_64:i386) echo "no engine runs $1 guests on an x86_64 host yet" ;;
	*) return 1 ;;
	esac
}
