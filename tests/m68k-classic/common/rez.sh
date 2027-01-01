# SPDX-License-Identifier: GPL-3.0-only
# Sourced by a fixture's build.sh: finds or builds Darling's own Rez (src/buildtools/Rez) and sets REZ.
#   ensure_rez TOP OUT      TOP = the repository root, OUT = a directory outside the worktree for the Rez build
# Environment: REZ (an existing Rez, used as is), BOOST_PREFIX (CMAKE_PREFIX_PATH when Boost wave, filesystem, thread, regex
# and program_options are not installed system-wide). Without REZ the build system decides whether Rez is up to date (any
# Rez source newer than the binary rebuilds it). The build refuses to start with less than 2 GB free on OUT or 2 GB
# available memory, and runs under whatever lock and ulimit the caller holds. ensure_rez returns 77 when there is no Rez to
# be had, REZ being unset and Boost not found: the fixture is skipped.
ensure_rez() {
	local top=$1 out=$2 min_mb=2048 free_mb mem_mb
	if [[ -n ${REZ:-} ]]; then
		REZ=$(realpath -- "$REZ")
		[[ -x $REZ ]] || { echo "rez.sh: REZ=$REZ is not executable" >&2; return 1; }
		return 0
	fi
	REZ=$out/rez-build/rez/Rez
	free_mb=$(df -Pm "$out" | awk 'NR==2 {print $4}')
	mem_mb=$(awk '/^MemAvailable:/ {print int($2 / 1024)}' /proc/meminfo)
	(( free_mb >= min_mb )) || { echo "rez.sh: less than $min_mb MB free for $out: not building Rez" >&2; return 1; }
	(( mem_mb >= min_mb )) || { echo "rez.sh: MemAvailable $mem_mb MB < $min_mb MB: not building Rez" >&2; return 1; }
	mkdir -p "$out/rez-wrap"
	cat > "$out/rez-wrap/CMakeLists.txt" <<CMAKE
cmake_minimum_required(VERSION 3.16)
project(fixture-rez CXX)
add_subdirectory("$top/src/buildtools/Rez" rez)
CMAKE
	[[ -f $out/rez-build/build.ninja ]] || cmake -G Ninja -S "$out/rez-wrap" -B "$out/rez-build" -DCMAKE_BUILD_TYPE=Release \
		${BOOST_PREFIX:+-DCMAKE_PREFIX_PATH="$BOOST_PREFIX"} > "$out/rez-configure.log" 2>&1 \
		|| { if grep -q 'package configuration file provided by "Boost\|Could NOT find Boost' "$out/rez-configure.log"; then
			echo "rez.sh: no Boost, so no Rez (set REZ or BOOST_PREFIX)" >&2; return 77; fi
		tail -20 "$out/rez-configure.log" >&2; echo "rez.sh: configuring Rez failed" >&2; return 1; }
	cmake --build "$out/rez-build" -j1 > "$out/rez-build.log" 2>&1 \
		|| { tail -20 "$out/rez-build.log" >&2; echo "rez.sh: building Rez failed" >&2; return 1; }
	[[ -x $REZ ]] || { echo "rez.sh: Rez not found at $REZ" >&2; return 1; }
}
