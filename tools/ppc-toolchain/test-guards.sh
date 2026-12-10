#!/usr/bin/env bash
# Negative tests for build.sh: the disk and RAM guards, the tarball checksum, the stage prerequisites, the
# SDK header links and the argument checks. df and free are replaced by exported shell functions, so nothing
# is downloaded or built.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
build=$here/build.sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export PPC_TC_PREFIX=$tmp/prefix PPC_TC_WORK=$tmp/work

df() {
	local mb=$FAKE_DISK_MB
	[[ $2 != "$PPC_TC_PREFIX" ]] || mb=${FAKE_PREFIX_DISK_MB:-$FAKE_DISK_MB}
	printf 'Filesystem 1048576-blocks Used Available Capacity Mounted on\n/dev/fake 99999 1 %s 1%% /fake\n' "$mb"
}
free() { printf '              total        used        free      shared  buff/cache   available\nMem:          16000         100       15000           1         900       %s\nSwap:             0           0           0\n' "$FAKE_MEM_MB"; }
export -f df free

failures=0
expect_fail() { # description expected-message command...
	local what=$1 pattern=$2 out
	shift 2
	if out=$("$@" 2>&1); then
		echo "FAIL $what: exited 0"
		failures=$((failures + 1))
	elif [[ $out != *"$pattern"* ]]; then
		echo "FAIL $what: no '$pattern' in: $out"
		failures=$((failures + 1))
	else
		echo "ok   $what"
	fi
}

mkdir -p "$PPC_TC_WORK/dl"
printf 'not a tarball\n' >"$PPC_TC_WORK/dl/gcc-16.2.0.tar.xz"

export FAKE_MEM_MB=16000
for stage_min in fetch:500 cctools:1000 gcc-stage1:3000 sysroot:500 gcc-final:6000 normalise:200; do
	stage=${stage_min%%:*}
	min=${stage_min##*:}
	FAKE_DISK_MB=$((min - 1)) expect_fail "$stage aborts at $((min - 1)) MB disk" "needs $min MB free" "$build" "$stage"
done
FAKE_DISK_MB=100000 FAKE_PREFIX_DISK_MB=999 expect_fail "only the prefix is short of disk" "needs 1000 MB free on $PPC_TC_PREFIX" "$build" cctools
FAKE_DISK_MB=abc expect_fail "unreadable df output" "cannot read the free disk" "$build" fetch

export FAKE_DISK_MB=100000
FAKE_MEM_MB=4095 expect_fail "cctools aborts at 4095 MB RAM" "needs 4096 MB of available memory" "$build" cctools
FAKE_DISK_MB=3000 FAKE_MEM_MB=4095 expect_fail "gcc-stage1 aborts at 4095 MB RAM" "needs 4096 MB of available memory" "$build" gcc-stage1
FAKE_DISK_MB=6000 FAKE_MEM_MB=4095 expect_fail "gcc-final aborts at 4095 MB RAM" "needs 4096 MB of available memory" "$build" gcc-final
FAKE_MEM_MB= expect_fail "unreadable free output" "cannot read the available memory" "$build" cctools

# Exactly at the thresholds the guards pass, so these reach the next check.
FAKE_DISK_MB=500 FAKE_MEM_MB=100 expect_fail "fetch needs no RAM, corrupt tarball fails the checksum" "checksum mismatch" "$build" fetch
FAKE_DISK_MB=3000 expect_fail "gcc-stage1 needs cctools first" "run the cctools stage first" "$build" gcc-stage1
FAKE_DISK_MB=500 FAKE_MEM_MB=100 expect_fail "sysroot needs cctools first" "run the cctools stage first" "$build" sysroot
FAKE_DISK_MB=6000 expect_fail "gcc-final needs cctools first" "run the cctools stage first" "$build" gcc-final
FAKE_DISK_MB=200 FAKE_MEM_MB=100 expect_fail "normalise needs gcc-final first" "run the gcc-final stage first" "$build" normalise

# With the cctools tools present (empty stand-ins: nothing here runs them) the next checks are reached.
mkdir -p "$PPC_TC_PREFIX/bin"
for tool in as ld; do : >"$PPC_TC_PREFIX/bin/powerpc-apple-darwin8-$tool"; chmod +x "$PPC_TC_PREFIX/bin/powerpc-apple-darwin8-$tool"; done
FAKE_DISK_MB=6000 expect_fail "gcc-final needs the sysroot first" "run the sysroot stage first" "$build" gcc-final

# A stand-in superproject whose SDK headers link into a submodule that is not checked out, and into a plain directory.
repo=$tmp/repo
sdk=$repo/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include
mkdir -p "$sdk" "$repo/src/libm" "$repo/src/external/xnu" "$repo/cmake/ppc/include"
git -C "$repo" init -q
git -C "$repo" update-index --add --cacheinfo 160000,0123456789012345678901234567890123456789,src/external/xnu
ln -s ../../../../../../../../src/external/xnu/bsd/sys/types.h "$sdk/types.h"
ln -s ../../../../../../../../src/external/xnu/osfmk/mach/mach.h "$sdk/mach.h"
touch "$repo/src/libm/math.h"
ln -s ../../../../../../../../src/libm/math.h "$sdk/math.h"
export PPC_TC_REPO=$repo
if [[ $("$build" sysroot-submodules) == src/external/xnu ]]; then
	echo "ok   sysroot-submodules lists the gitlink once and not the plain directory"
else
	echo "FAIL sysroot-submodules printed: $("$build" sysroot-submodules 2>&1)"
	failures=$((failures + 1))
fi
FAKE_DISK_MB=500 FAKE_MEM_MB=100 expect_fail "sysroot refuses headers that link into missing submodules" "2 SDK headers link into submodules that are not checked out" "$build" sysroot
unset PPC_TC_REPO

# The cctools pin: a directory that is not the pinned checkout is refused before any build.
mkdir "$tmp/not-git" "$tmp/wrong-head"
git -C "$tmp/wrong-head" init -q
git -C "$tmp/wrong-head" -c commit.gpgsign=false -c user.name=t -c user.email=t@example.com commit -q --allow-empty -m x
mkdir "$tmp/wrong-head/empty-submodule-dir"
PPC_TC_CCTOOLS_PORT=$tmp/not-git expect_fail "cctools-port that is not a checkout" "is not a git checkout" "$build" cctools
PPC_TC_CCTOOLS_PORT=$tmp/wrong-head/empty-submodule-dir expect_fail "uninitialised submodule directory" "not the top of its own git checkout" "$build" cctools
PPC_TC_CCTOOLS_PORT=$tmp/wrong-head expect_fail "cctools-port at another commit" "the superproject pins" "$build" cctools

expect_fail "no stage" "usage" "$build"
expect_fail "unknown stage" "unknown stage 'bogus'" "$build" fetch bogus
expect_fail "sysroot-submodules takes no stage" "takes no other argument" "$build" sysroot-submodules fetch
PPC_TC_JOBS=0 expect_fail "bad job count" "PPC_TC_JOBS" "$build" fetch
PPC_TC_PREFIX=relative expect_fail "relative prefix" "absolute" "$build" fetch

((failures == 0)) || { echo "$failures failure(s)"; exit 1; }
echo "all guard tests passed"
