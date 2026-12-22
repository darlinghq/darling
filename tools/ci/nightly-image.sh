#!/usr/bin/env bash
# usage: nightly-image.sh <distro>: prints the container image to use, importing it if need be
set -euo pipefail
if [[ $1 = --list ]]; then
	echo ubuntu-26.04 debian-13 fedora-44 fedora-45 arch
	exit
fi
case $1 in
ubuntu-26.04) echo ubuntu:26.04 ;;
debian-13) echo debian:13 ;;
fedora-44 | fedora-45) echo "fedora:${1#fedora-}" ;;
arch)
	[[ $(uname -m) = aarch64 ]] || { echo archlinux:base-devel; exit; }
	# Docker Hub has no official Arch Linux ARM image, so it is made from the project's root file system
	key=68B3537F39A313B3E574D06777193F152BDBE6A6 # Arch Linux ARM Build System
	tarball=ArchLinuxARM-aarch64-latest.tar.gz
	{
		cd "$(mktemp -d)"
		export GNUPGHOME=$PWD/gnupg
		mkdir -m700 gnupg
		for f in "$tarball" "$tarball.sig"; do curl -fsSL --retry 3 -O "http://os.archlinuxarm.org/os/$f"; done
		gpg --batch --keyserver hkps://keyserver.ubuntu.com --recv-keys "$key"
		gpg --batch --status-fd 1 --verify "$tarball.sig" "$tarball" | tee status
		grep -Eq "^\[GNUPG:\] VALIDSIG .*$key" status
		sha256sum "$tarball"
		docker import "$tarball" alarm
	} >&2
	echo alarm ;;
*) echo "unknown distribution: $1" >&2; exit 1 ;;
esac
