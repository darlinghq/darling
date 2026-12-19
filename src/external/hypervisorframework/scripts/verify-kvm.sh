#!/bin/bash
#
# verify-kvm.sh — build and run the full Hypervisor.framework test suite
# against real Linux KVM.
#
# Run this on an arm64 Linux host (or inside a container on one) that has
# /dev/kvm. It builds libHypervisor.so and the test binary, then executes the
# end-to-end test: create a VM, map guest RAM, run a real AArch64 guest on a
# vCPU, and verify the guest's side effects.
#
# Usage: scripts/verify-kvm.sh
#
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

echo "=============================================================="
echo " Hypervisor.framework — KVM verification"
echo "=============================================================="

# --- environment ------------------------------------------------------------
echo
echo "host:      $(uname -s) $(uname -m)"
if [[ -r /etc/os-release ]]; then
    # shellcheck disable=SC1091
    . /etc/os-release && echo "distro:    ${PRETTY_NAME:-unknown}"
fi

if [[ "$(uname -m)" != "aarch64" && "$(uname -m)" != "arm64" ]]; then
    echo
    echo "WARNING: this backend targets arm64 guests."
    echo "         Detected $(uname -m); the KVM ABI used here is arm64-specific."
fi

if [[ ! -e /dev/kvm ]]; then
    echo
    echo "FAIL: /dev/kvm does not exist."
    echo
    echo "  This host cannot run the KVM backend. Causes:"
    echo "    - running inside a VM without nested virtualization"
    echo "    - no KVM module loaded (try: modprobe kvm)"
    echo "    - container started without --device /dev/kvm"
    echo
    exit 2
fi

if [[ ! -r /dev/kvm || ! -w /dev/kvm ]]; then
    echo
    echo "FAIL: /dev/kvm exists but is not readable/writable by $(id -un)."
    echo "      Add the user to the 'kvm' group, or run with sufficient privileges."
    echo
    ls -l /dev/kvm
    exit 2
fi

echo "kvm:       /dev/kvm present ($(ls -l /dev/kvm | awk '{print $1, $3, $4}'))"

# --- build ------------------------------------------------------------------
echo
echo "-- building"
cmake -S "$ROOT" -B "$ROOT/build/linux" -DCMAKE_BUILD_TYPE=Release >/dev/null || exit 1
cmake --build "$ROOT/build/linux" --parallel "$(nproc 2>/dev/null || echo 2)" || exit 1

# --- run --------------------------------------------------------------------
echo
echo "-- running the suite"
"$ROOT/build/linux/test_hypervisor"
status=$?

echo
if [[ $status -eq 0 ]]; then
    echo "RESULT: PASS (exit 0)"
else
    echo "RESULT: FAIL (exit $status)"
fi
exit $status