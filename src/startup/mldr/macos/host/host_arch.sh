# SPDX-License-Identifier: GPL-3.0-only
# Sourced by scripts: sets HOST_ARCH (arm64 or x86_64) from the machine running them, the HA-build seam of the shell side.
# HOST_ARCH is for host tools (launchers, machsrv, probes, reference builds). A guest build keeps its own -arch.
# Under `arch -x86_64` (Rosetta) uname reports x86_64, so the smoke harness selects the x86_64 host by itself.

case "$(uname -m)" in
arm64|aarch64) HOST_ARCH=arm64 ;;
x86_64) HOST_ARCH=x86_64 ;;
*) echo "FAIL: unsupported host architecture $(uname -m)" >&2; exit 2 ;;
esac
export HOST_ARCH

# require_host_arch ARCH WHY: an explicit, named requirement instead of a silent gate
require_host_arch() {
	[ "$HOST_ARCH" = "$1" ] || { echo "FAIL: $1 host expected ($2), this is $HOST_ARCH" >&2; exit 2; }
}
