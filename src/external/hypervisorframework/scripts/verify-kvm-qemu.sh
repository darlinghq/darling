#!/bin/bash
# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
#
# verify-kvm-qemu.sh — run the KVM test suite on a machine that has no
# /dev/kvm, by booting an arm64 Linux guest under QEMU with emulated EL2.
#
# Why this works: KVM needs the guest kernel to run at EL2 (VHE). QEMU's TCG
# can emulate the ARM Virtualization Extensions with -M virt,virtualization=on,
# so the guest kernel initialises KVM and creates /dev/kvm even though the
# host has no hardware virtualization to offer. It is slow (fully emulated),
# but the test suite only runs for a fraction of a second of guest time.
#
# This is how the suite was validated on an Apple M1, which has no nested
# virtualization (Apple added it only from M3). On a real arm64 Linux host
# with /dev/kvm, use scripts/verify-kvm.sh instead - it is far faster.
#
# Requirements (macOS): qemu (brew install qemu), curl, ssh.
#
# Usage: scripts/verify-kvm-qemu.sh [work-dir]
#
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="${1:-$ROOT/build/qemu-verify}"
SSH_PORT="${SSH_PORT:-2222}"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"

mkdir -p "$WORK"
cd "$WORK" || exit 1

need() { command -v "$1" >/dev/null 2>&1 || { echo "error: missing '$1'" >&2; exit 1; }; }
need qemu-system-aarch64
need qemu-img
need ssh
need curl

echo "=============================================================="
echo " Hypervisor.framework - KVM verification under emulated EL2"
echo "=============================================================="
echo "host:      $(uname -s) $(uname -m)"
echo "qemu:      $(qemu-system-aarch64 --version | head -1)"
echo "work dir:  $WORK"
echo

# ---------------------------------------------------------------- firmware --
FW_DIR="$(dirname "$(command -v qemu-system-aarch64)")/../share/qemu"
[[ -f "$FW_DIR/edk2-aarch64-code.fd" ]] || FW_DIR=/opt/homebrew/share/qemu
if [[ ! -f "$FW_DIR/edk2-aarch64-code.fd" ]]; then
    echo "error: EDK2 arm64 firmware not found (looked in $FW_DIR)" >&2
    exit 1
fi

# ------------------------------------------------------------------- image --
if [[ ! -f ubuntu.img ]]; then
    echo "-- downloading Ubuntu arm64 cloud image"
    curl -fL --progress-bar -o ubuntu.img \
        "https://cloud-images.ubuntu.com/noble/current/noble-server-cloudimg-arm64.img" || exit 1
fi
[[ -f disk.qcow2 ]] || qemu-img create -f qcow2 -b ubuntu.img -F qcow2 disk.qcow2 8G >/dev/null

# --------------------------------------------------------------- cloud-init --
if [[ ! -f seed.iso ]]; then
    echo "-- building cloud-init seed"
    rm -f id_ed25519 id_ed25519.pub
    ssh-keygen -t ed25519 -N "" -f id_ed25519 -C hvf-verify >/dev/null
    mkdir -p seed
    cat > seed/user-data <<EOF
#cloud-config
hostname: kvmverify
users:
  - name: ubuntu
    sudo: ALL=(ALL) NOPASSWD:ALL
    shell: /bin/bash
    lock_passwd: true
    ssh_authorized_keys:
      - $(cat id_ed25519.pub)
ssh_pwauth: false
EOF
    printf 'instance-id: kvmverify-001\nlocal-hostname: kvmverify\n' > seed/meta-data
    hdiutil makehybrid -iso -joliet -default-volume-name cidata -o seed.iso seed >/dev/null 2>&1 \
        || genisoimage -output seed.iso -volid cidata -joliet -rock seed/user-data seed/meta-data
fi

SSH_OPTS=(-i id_ed25519 -p "$SSH_PORT" -o StrictHostKeyChecking=no
          -o UserKnownHostsFile=/dev/null -o ConnectTimeout=30 -o BatchMode=yes)

stop_vm() {
    if [[ -f qemu.pid ]]; then
        kill "$(cat qemu.pid)" 2>/dev/null
        rm -f qemu.pid
    fi
}
trap stop_vm EXIT

# --------------------------------------------------------------------- boot --
echo
echo "-- booting guest with emulated EL2 (this is slow, be patient)"
stop_vm
rm -f qemu.log serial.log
cp -f "$FW_DIR/edk2-aarch64-vars.fd" vars.fd 2>/dev/null
qemu-system-aarch64 \
    -M virt,virtualization=on \
    -cpu max -smp 2 -m 2048 \
    -accel tcg,thread=multi \
    -drive if=pflash,format=raw,unit=0,file="$FW_DIR/edk2-aarch64-code.fd",readonly=on \
    -drive if=pflash,format=raw,unit=1,file=vars.fd \
    -drive if=virtio,file=disk.qcow2,format=qcow2 \
    -drive if=virtio,file=seed.iso,format=raw,readonly=on \
    -netdev user,id=n0,hostfwd=tcp::"$SSH_PORT"-:22 \
    -device virtio-net-pci,netdev=n0 \
    -display none -serial file:serial.log -monitor none \
    > qemu.log 2>&1 &
echo $! > qemu.pid

echo "-- waiting for SSH (up to 15 minutes under emulation)"
ready=0
for _ in $(seq 1 360); do
    if ssh "${SSH_OPTS[@]}" ubuntu@127.0.0.1 'true' 2>/dev/null; then ready=1; break; fi
    sleep 5
done
if [[ $ready -ne 1 ]]; then
    echo "error: guest did not become reachable; see $WORK/serial.log" >&2
    tail -20 serial.log 2>/dev/null
    exit 1
fi

# ------------------------------------------------------------- kvm presence --
echo
echo "-- checking /dev/kvm inside the guest"
ssh "${SSH_OPTS[@]}" ubuntu@127.0.0.1 'ls -l /dev/kvm; sudo dmesg | grep -i "kvm \[" | head -4' 2>/dev/null

# ------------------------------------------------------------------ toolchain --
echo
echo "-- installing build tools in the guest (once)"
ssh "${SSH_OPTS[@]}" ubuntu@127.0.0.1 'command -v gcc >/dev/null && echo "gcc present" || {
    sudo apt-get update -qq && sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq gcc make; }
    sudo usermod -aG kvm ubuntu' 2>&1 | tail -3

# ------------------------------------------------------------------- source --
echo
echo "-- copying source into the guest"
tar czf hv-src.tgz --no-xattrs \
    --exclude=build --exclude=.git --exclude=vendor/qemu \
    -C "$ROOT" Hypervisor tests CMakeLists.txt scripts Dockerfile 2>/dev/null
scp -i id_ed25519 -P "$SSH_PORT" -o StrictHostKeyChecking=no \
    -o UserKnownHostsFile=/dev/null -q hv-src.tgz ubuntu@127.0.0.1:/home/ubuntu/ || exit 1

# -------------------------------------------------------------------- build --
echo
echo "-- building and running the suite"
ssh "${SSH_OPTS[@]}" ubuntu@127.0.0.1 \
    'cd /home/ubuntu && rm -rf hv && mkdir hv && tar xzf hv-src.tgz -C hv 2>/dev/null &&
     cd hv && chmod +x scripts/*.sh &&
     sg kvm -c "make -f tests/Makefile test"' 2>&1 | tee "$WORK/test-result.log"
status=${PIPESTATUS[0]}

echo
if grep -q 'failed: 0' "$WORK/test-result.log" 2>/dev/null && [[ $status -eq 0 ]]; then
    echo "RESULT: PASS - full suite executed against real KVM"
    echo "Full log: $WORK/test-result.log"
else
    echo "RESULT: FAIL (exit $status)"
fi
exit $status