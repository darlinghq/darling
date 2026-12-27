#!/usr/bin/env bash
# Builds the Linux-only part of Darling (install component core_native) in a distribution's container.
# usage, as root: nightly-native.sh <darling checkout> <output directory>
# Leaves the install tree in <output>/core_native and, with its modes, in <output>/core_native.tar.
set -euo pipefail
src=$(realpath "$1"); mkdir -p "$2"; out=$(realpath "$2"); build=$out/build tree=$out/core_native
[[ ! -e $tree ]] || { echo "$tree already exists" >&2; exit 1; }
. /etc/os-release
# the checkout belongs to another user; CMake asks git for the commit
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0='*'

# debian/rules
options=(-DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DDEBIAN_PACKAGING=ON
	-DCMAKE_INSTALL_MESSAGE=NEVER -DCOMPONENTS=stock,jsc,cli_extra,cli_dev_gui_stubs -DCMAKE_BUILD_TYPE=RelWithDebInfo)
case $ID in
ubuntu | debian)
	export DEBIAN_FRONTEND=noninteractive
	apt-get update -q
	apt-get install -yq --no-install-recommends build-essential file git
	apt-get build-dep -yq --no-install-recommends "$src"
	;;
fedora)
	dnf install -yq dnf5-plugins file git-core
	# some of the spec's packages are only for the Mach-O part (python2) and are not in every release
	dnf builddep -yq --skip-unavailable --define '_without_macho 1' "$src/rpm/SPECS/darling.spec"
	# rpm/SPECS/darling.spec
	options=(-DCMAKE_INSTALL_PREFIX=/usr -DOpenGL_GL_PREFERENCE=GLVND -DDEBIAN_PACKAGING=ON)
	;;
arch | archarm)
	pacman_options=(-Syu --noconfirm --needed)
	if [[ $ID = archarm ]]; then
		pacman-key --init
		pacman-key --populate archlinuxarm
		# a container has no use for the kernel of the root file system, and pacman's download
		# sandbox and free space check do not work in one
		pacman_options+=(--disable-sandbox --ignore 'linux-aarch64,linux-firmware*')
		sed -i 's/^CheckSpace/#CheckSpace/' /etc/pacman.conf
	fi
	pacman "${pacman_options[@]}" base-devel clang llvm cmake git file python pkgconf libcap \
		libbsd openssl libxml2 dbus cairo gdk-pixbuf2 glib2 librsvg libjpeg-turbo libpng libtiff giflib libpipewire \
		freetype2 fontconfig libx11 libxext libxrandr libxi libxcursor xorgproto linux-api-headers
	;;
*) echo "unsupported distribution: $ID" >&2; exit 1 ;;
esac

SECONDS=0
env -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS cmake -S "$src" -B "$build" "${options[@]}" -DDARLING_BUILD_MACHO=OFF
cmake --build "$build" -j "$(nproc)"
DESTDIR=$tree cmake -DCOMPONENT=core_native -P "$build/cmake_install.cmake"
echo "elapsed: $((SECONDS / 60))m $((SECONDS % 60))s"

case $(uname -m) in
x86_64) machine=X86-64 ;;
aarch64) machine=AArch64 ;;
*) echo "unsupported CPU: $(uname -m)" >&2; exit 1 ;;
esac
status=0
fail() { echo "FAIL: $*" >&2; status=1; }
for program in bin/darling bin/darlingserver libexec/darling/bin/mldr libexec/darling/usr/libexec/darling/mldr; do
	path=$tree/usr/$program
	if [[ ! -f $path ]]; then fail "usr/$program is missing"; continue; fi
	stat -c '%A %a usr/'"$program" "$path"
	file -b "$path"
	[[ -x $path ]] || fail "usr/$program is not executable"
	LC_ALL=C readelf -h "$path" | grep -q "Machine:.*$machine\$" || fail "usr/$program is not built for $machine"
done
[[ -u $tree/usr/bin/darling ]] || fail 'usr/bin/darling is not setuid'
# CMake leaves these out without an error when librsvg or libpipewire is missing; Debian installs libraries without the x bit
for library in svg pwclient; do
	path=usr/libexec/darling/lib/libdarling-$library.so
	LC_ALL=C readelf -h "$tree/$path" | grep -q "Machine:.*$machine\$" || fail "$path is missing or not built for $machine"
done

echo 'NEEDED:'
# readelf complains about every file that is not ELF
needed=$(find "$tree" -type f -exec env LC_ALL=C readelf -d {} + 2>/dev/null |
	sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | sort -u) || true
[[ $needed == *libc.so.6* ]] || fail 'no ELF file names the C library'
echo "$needed"

tar -C "$out" -cpf "$out/core_native.tar" core_native
exit $status
