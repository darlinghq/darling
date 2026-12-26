#!/usr/bin/env bash
# usage: nightly-macho.sh <output directory>, in the root of the checkout, on an Ubuntu 26.04 CI machine.
# Builds the Mach-O part of Darling and leaves <output>/<distro>/trees.tar.zst for every distribution.
# The Mach-O files name the sonames of the host's FFmpeg, libjpeg and LLVM, so for each further
# distribution its development files replace this machine's and what depends on them is rebuilt.
set -euo pipefail
[[ ${CI:-} = true ]] || { echo 'this replaces files under /usr: run it on a throwaway CI machine only' >&2; exit 1; }
. /etc/os-release
[[ $ID-$VERSION_ID = ubuntu-26.04 ]] || { echo "needs Ubuntu 26.04, not $ID $VERSION_ID" >&2; exit 1; }
mkdir -p "$1"
out=$(realpath "$1") ci=$(dirname "$(realpath "${BASH_SOURCE[0]}")")
inc=/usr/include/x86_64-linux-gnu lib=/usr/lib/x86_64-linux-gnu
av=(libavcodec libavformat libavutil libswresample libswscale)
libs=("${av[@]}" libjpeg)
components=$(make -s -f debian/rules --eval 'p: ; @echo $(DARLING_COMPONENTS)' p)

sonames() { # <directory holding the .so files>
	local l
	for l in "${libs[@]}"; do readelf -d "$1/$l.so" | sed -n 's/.*(SONAME).*\[\(.*\)\]/\1/p'; done | sort
}

fetch() { # <distro> <directory>: copies its FFmpeg and libjpeg headers and libraries there
	local install
	case $1 in
	debian-13) install='apt-get update -q && apt-get install -yq --no-install-recommends libavcodec-dev \
		libavformat-dev libavutil-dev libswresample-dev libswscale-dev libjpeg62-turbo-dev' ;;
	fedora-*) install='dnf install -yq findutils libavcodec-free-devel libavformat-free-devel \
		libavutil-free-devel libswresample-free-devel libswscale-free-devel libjpeg-turbo-devel' ;;
	arch) install='pacman -Syu --noconfirm --needed ffmpeg libjpeg-turbo' ;;
	*) echo "no development packages are listed for $1" >&2; return 1 ;;
	esac
	docker run --rm -v "$2:/out" "$("$ci/nightly-image.sh" "$1")" bash -euc '
		eval "$1" >/dev/null; shift
		mkdir /out/include /out/jpeg /out/lib
		for l; do
			so=$(find /usr/lib /usr/lib64 -name "$l.so" -print -quit)
			cp -L "$so" /out/lib/
			[ "$l" = libjpeg ] || cp -rL "$(find /usr/include -type d -name "$l" -print -quit)" /out/include/
		done
		find /usr/include -maxdepth 2 \( -name jpeglib.h -o -name jmorecfg.h -o -name jerror.h -o -name "jconfig*.h" \) \
			-exec cp -L -t /out/jpeg {} +
		chmod -R a+rX /out' _ "$install" "${libs[@]}"
}

replace() { # <directory filled by fetch>: nothing can still find this machine's own files afterwards
	local l
	for l in "${av[@]}"; do
		sudo rm -rf "${inc:?}/${l:?}" "/usr/include/${l:?}"
		sudo cp -r "$1/include/$l" "$inc/"
	done
	sudo find /usr/include "$inc" -maxdepth 1 \
		\( -name jpeglib.h -o -name jmorecfg.h -o -name jerror.h -o -name 'jconfig*.h' \) -delete
	sudo cp "$1"/jpeg/*.h "$inc/"
	for l in "${libs[@]}"; do
		sudo rm -f "${lib:?}/${l:?}.so"
		sudo cp "$1/lib/$l.so" "$lib/"
	done
	# the wrapper rules do not depend on the host library, so remove what they generated
	for l in "${av[@]#lib}"; do find debbuild/src -path "*/CoreAudio/$l.c" -delete; done
	find debbuild/src -path '*/native/jpeg.c' -delete
}

pack() { # <distro> <directory holding its .so files> <its LLVM major>
	local tree=${out:?}/${1:?}/tree
	rm -rf debian/tmp
	# the install step of the packages, into directories named after the components
	make -s -f debian/rules override_dh_auto_install-indep PACKAGE_SUFFIXES="$components" >/dev/null
	mv debian/tmp "$tree"
	# elfdep fails on every file that is not Mach-O
	find "$tree" -type f -size +4k -print0 |
		{ xargs -0 -n1 -P4 debbuild/src/buildtools/elfdep --classify 2>/dev/null || true; } |
		awk '$2 ~ /^lib(avcodec|avformat|avutil|swresample|swscale|jpeg)\.so/ { print $2 }' | sort -u >"$out/$1/names"
	diff <(sonames "$2") "$out/$1/names" ||
		{ echo "$1: the libraries the trees name (>) are not the distribution's (<)" >&2; return 1; }
	# CMake only warns when it cannot use LLVM_DIR and takes another LLVM for Metal
	grep -aqE "libLLVM(-$3\.so|\.so\.$3\.)" "$tree"/*/usr/libexec/darling/usr/lib/darling/libiridium.dylib ||
		{ echo "$1: libiridium.dylib is missing or does not name LLVM $3" >&2; return 1; }
	# shellcheck disable=SC2086 # a list of names
	(cd "$tree" && mkdir -p $components)
	# the package job extracts as root and packages the owners it finds
	# shellcheck disable=SC2086
	tar -C "$tree" --owner=0 --group=0 -I 'zstd -T0' -cf "$out/$1/partial" $components
	mv "$out/$1/partial" "$out/$1/trees.tar.zst"
	rm -rf "${tree:?}"
}

distro() { # <distro>
	local dev=$out/$1/dev llvm=21
	mkdir -p "$out/$1"
	# the full build is this distribution's own
	if [[ $1 = ubuntu-26.04 ]]; then
		pack "$1" "$lib" "$llvm"
		return
	fi
	[[ $1 != debian-13 ]] || llvm=19
	mkdir "$dev"
	fetch "$1" "$dev"
	replace "$dev"
	cmake "-DLLVM_DIR=/usr/lib/llvm-$llvm/lib/cmake/llvm" debbuild
	make -f debian/rules override_dh_auto_build-indep
	pack "$1" "$dev/lib" "$llvm"
}

make -f debian/rules override_dh_auto_configure-indep override_dh_auto_build-indep
failed=
# ubuntu-26.04 is first in the list: it has to be packed before its files are replaced
for d in $("$ci/nightly-image.sh" --list); do
	# not "distro || ...", which would turn set -e off inside it
	set +e
	(set -e; distro "$d")
	status=$?
	set -e
	((status == 0)) || failed+=" $d"
done
[[ -z $failed ]] || { echo "FAILED:$failed" >&2; exit 1; }
