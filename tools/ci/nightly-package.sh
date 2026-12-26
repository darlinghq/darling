#!/usr/bin/env bash
# usage, as root in the distribution's container: nightly-package.sh <work directory>, with DATE set.
# Packages <work>/trees with the checkout <work>/darling into <work>/out.
set -euo pipefail
work=$1
mkdir "$work/out"
cd "$work/darling"
. /etc/os-release
case $ID in
ubuntu | debian)
	export DEBIAN_FRONTEND=noninteractive DEB_DATE=$DATE
	apt-get update -q
	apt-get install -yq --no-install-recommends ca-certificates devscripts equivs debhelper lsb-release fakeroot
	mk-build-deps -i -r -t 'apt-get --no-install-recommends -yq' debian/control
	only=()
	# the Architecture: all packages come from the x86_64 job alone
	[[ $(uname -m) != aarch64 ]] || only=(--arch-only)
	tools/debian/make-deb --prebuilt "$work/trees" "${only[@]}"
	find .. -maxdepth 1 -name '*.deb' ! -name '*-dbgsym_*' -exec cp -t "$work/out" {} +
	;;
fedora)
	dnf install -yq sudo rpm-build clang glibc-devel cmake python3 findutils diffutils tar gzip perl-generators
	DARLING_SRC=$PWD DARLING_COMMIT_DATE=$DATE DARLING_PREBUILT_TREES=$work/trees bash rpm/build.bsh
	# darling-macho-deps only serves the build
	find ~/rpmbuild/RPMS -name '*.rpm' ! -name 'darling-macho-deps-*' -exec cp -t "$work/out" {} +
	;;
arch | archarm)
	. tools/ci/nightly-pacman.sh
	pacman_sync base-devel python cmake clang lld
	useradd -m builder
	chown -R builder . "$work/out"
	cd arch
	# makepkg refuses to run as root, but a few files of the guest system are readable by root only
	HOME=/home/builder DARLING_PREBUILT_TREES=$work/trees DARLING_COMMIT_DATE=$DATE PKGDEST=$work/out \
		setpriv --reuid=builder --regid=builder --init-groups --inh-caps=+dac_override --ambient-caps=+dac_override makepkg
	;;
*) echo "unsupported distribution: $ID" >&2; exit 1 ;;
esac
