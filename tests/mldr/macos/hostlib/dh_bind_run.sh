#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds and runs hl_dh_bind_test alone on the host arch: the mutants of the marshaller paths that this test protects
# are run through it, so that a mutant another test kills first does not hide that this one does not see it.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="${SRC_ROOT:-$(cd "$HERE/../../../.." && pwd)}"
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
HL="$ROOT/src/startup/mldr/macos/hostlib"
D="$(mktemp -d "${TMPDIR:-/tmp}/dhbind.XXXXXX")"; trap 'rm -rf "$D"' EXIT
echo "== hl_dh_bind_test"
cc -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -DHL_TEST -Wno-missing-field-initializers -I"$ROOT/src/desktop-integration/darlinghost/include" \
	-o "$D/t" "$HERE/hl_dh_bind_test.c" "$ROOT/src/startup/mldr/emu/hostlib/gen/libdarlinghost.c" "$HL/hl_flat.c" "$HL/hl_abi.c" "$HL/hl_host.c"
"$D/t"
