#!/usr/bin/env bash
# usage, as root in a clean privileged container: nightly-check.sh <packages> <output>, with DISTRO set.
# Installs this CPU's packages as a user would, starts Darling twice, then writes them to
# <output>/darling-<DISTRO>-<x86_64|arm64>.tar, the file that gets published. /prefix must be a real
# file system.
set -euo pipefail
here=$(dirname "$(realpath "$0")") pkg=$(realpath "$1")
mkdir -p "$2"; out=$(realpath "$2")
. /etc/os-release
cpu=$(uname -m)
set_dir=$(mktemp -d); chmod 755 "$set_dir"
shopt -s nullglob
# darling-cli-devenv is left out: it conflicts with darling-gui
case $ID in
ubuntu | debian)
	cp "$pkg"/*_all.deb "$pkg"/*_"$(dpkg --print-architecture)".deb "$set_dir"
	rm -f "$set_dir"/darling-cli-devenv_*
	export DEBIAN_FRONTEND=noninteractive
	apt-get update -q
	apt-get install -yq "$set_dir"/*.deb
	;;
fedora)
	cp "$pkg"/*.noarch.rpm "$pkg"/*."$cpu".rpm "$set_dir"
	rm -f "$set_dir"/darling-cli-devenv-0*
	# the image is older than the repositories, and dnf leaves out a recommended package without a word if it
	# needs a newer version of an installed one
	dnf upgrade -yq
	# for su and useradd
	dnf install -yq util-linux shadow-utils
	# the packages only recommend FFmpeg, and container images may turn recommendations off
	dnf install -y --setopt=install_weak_deps=True "$set_dir"/*.rpm
	;;
arch | archarm)
	cp "$pkg"/*-"$cpu".pkg.tar.zst "$set_dir"
	. "$here/nightly-pacman.sh"
	# else pacman picks a vulkan-driver provider by itself
	pacman_sync vulkan-swrast
	pacman -U --noconfirm "$set_dir"/*.pkg.tar.zst
	;;
*) echo "unsupported distribution: $ID" >&2; exit 1 ;;
esac

useradd -m tester
chown tester /prefix
# Darling starts without FFmpeg, so call each library from inside: the packages have to pull in the right one
cat > /home/tester/ffmpeg.py <<'PYTHON'
# not ctypes: importing it creates a callback, which crashes on arm64
import _ctypes
for name in "avcodec", "avformat", "avutil", "swresample", "swscale":
    lib = _ctypes.dlopen("/usr/lib/native/lib%s.dylib" % name, 2)
    print(name, _ctypes.call_function(_ctypes.dlsym(lib, name + "_version"), ()))
PYTHON
chmod 644 /home/tester/ffmpeg.py
for i in 1 2; do
	echo "-- start $i"
	su tester -c 'DPREFIX=/prefix/p timeout 300 darling shell sh -c "sw_vers; uname -a; python2.7 /Volumes/SystemRoot/home/tester/ffmpeg.py && echo BOOTED"' 2>&1 | tee boot.log
	grep -q '^BOOTED' boot.log
	su tester -c 'DPREFIX=/prefix/p timeout 60 darling shutdown'
done

[[ $cpu != aarch64 ]] || cpu=arm64
# names only, so that unpacking does not change the mode of the directory it is done in
cd "$set_dir"
tar -cf "$out/darling-$DISTRO-$cpu.tar" -- *
