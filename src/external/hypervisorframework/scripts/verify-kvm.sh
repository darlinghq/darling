#!/bin/bash
# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
#
# verify-kvm.sh — build and run the full Hypervisor.framework test suite
# against real Linux KVM.
#
# Run this on an arm64 or x86_64 Linux host (or inside a container on one)
# that has /dev/kvm. It builds libHypervisor.so and the test binary for the
# host architecture, then executes the end-to-end test: create a VM, map guest
# RAM, run a real guest on a vCPU, and verify the guest's side effects.
#
#   arm64   AArch64 guest; hv_vcpu_* register and system-register API
#   x86_64  long-mode x86_64 guest; hv_vcpu_read_register / VMCS API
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

case "$(uname -m)" in
    aarch64|arm64) echo "slice:     arm64 (AArch64 guest)" ;;
    x86_64|amd64)  echo "slice:     x86_64 (long-mode guest)" ;;
    *)
        echo
        echo "FAIL: no KVM backend for this architecture: $(uname -m)"
        echo "      Supported: arm64 and x86_64."
        exit 2
        ;;
esac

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