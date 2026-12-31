#!/bin/sh
# Usage: sh tests/host-xnu/run.sh [BUILD_DIR]
# Black-box test of the DARLING_HOST_XNU build, run on macOS: builds libsystem_kernel for arm64 and x86_64 and checks
# what came out. Needs cmake, ninja, the compiler tools of Xcode or its command line tools, and the submodules. A build
# directory given as argument is kept and reused; without one a temporary one is made and removed.
set -u
unset CDPATH
src=$(cd "$(dirname "$0")/../.." && pwd -P)
here=$src/tests/host-xnu
if [ $# -gt 0 ]; then
	mkdir -p "$1" && build=$(cd "$1" && pwd -P) || exit 1
else
	build=$(mktemp -d) && build=$(cd "$build" && pwd -P) || exit 1
	trap 'rm -rf "$build"' EXIT
fi
pinned=13.0
libdir=src/external/xnu/darling/src/libsystem_kernel
failed=0
skipped=

pass() { echo "PASS $1"; }
fail() { echo "FAIL $1"; failed=1; }
# result CHECK_NAME FILE: passes when FILE, the list of what is wrong, is empty
result() {
	if [ -s "$2" ]; then
		fail "$1"
		sed 's/^/    /' "$2" | head -20
	else
		pass "$1"
	fi
}

# show FILE: its start and its end, where a killed program says how far it came
show() {
	if [ "$(wc -l < "$1")" -le 20 ]; then cat "$1"; else head -10 "$1"; echo ...; tail -10 "$1"; fi | sed 's/^/    /'
}

# Printed because the _os_cpu_number() check relies on the register in which macOS 26.1 keeps the number, which is
# undocumented
echo "host-xnu: macOS $(sw_vers -productVersion), $(uname -m)"

# (c), the lists alone: a name that only one architecture exports is one that is known to
sed -e 's/#.*//' -e '/^[[:space:]]*$/d' "$here/exports-arch-only.txt" | awk '{print $1, $2}' | LC_ALL=C sort > "$build/arch-only.expected"
{
	LC_ALL=C comm -23 "$here/exports-arm64.txt" "$here/exports-x86_64.txt" | sed 's/^/arm64 /'
	LC_ALL=C comm -13 "$here/exports-arm64.txt" "$here/exports-x86_64.txt" | sed 's/^/x86_64 /'
} | LC_ALL=C sort > "$build/arch-only.found"
diff "$build/arch-only.expected" "$build/arch-only.found" > "$build/arch-only.diff"
result "(c) names in one export list only are in exports-arch-only.txt" "$build/arch-only.diff"

# build ARCHS DIRECTORY: a plain ninja, of the libraries below DIRECTORY
build_for() {
	lib=$2/$libdir/libsystem_kernel_firstpass.dylib
	mkdir -p "$2/test"
	rm -f "$lib"
	cmake -S "$src" -B "$2" -G Ninja -DDARLING_HOST_XNU=ON "-DDARLING_ARCHS=$1" > "$2/test/configure.log" 2>&1 &&
		ninja -C "$2" -j "${HOST_XNU_JOBS:-4}" > "$2/test/build.log" 2>&1 && [ -f "$lib" ]
}
build_errors() {
	grep -E -A3 'error:|^CMake Error|^FAILED' "$1/test/configure.log" "$1/test/build.log" 2>/dev/null | head -20 | sed 's/^/    /'
}

# (b), (c), (d) and (g) of one slice: check_slice ARCH DIRECTORY LABEL
check_slice() {
	arch=$1
	label=$3
	lib=$2/$libdir/libsystem_kernel_firstpass.dylib
	static=$2/$libdir/libsystem_kernel_static64.a
	t=$2/test/$arch
	mkdir -p "$t"

	# (b)
	nm -arch $arch -uj "$lib" | LC_ALL=C sort > "$t/undefined"
	printf '%s\n' _calloc | diff - "$t/undefined" > "$t/undefined.diff"
	result "(b) $label: undefined symbols" "$t/undefined.diff"
	# a current XNU kills a send through the legacy traps in native programs: no object imports one, and mach_msg's
	# imports the new one. Skip arch-only objects that lack this slice (for example x86_64 select-pre1050.c.o).
	{
		if find "$2/$libdir" -name '*.o' -exec sh -c '
			arch=$1
			shift
			for obj do
				archs=$(lipo -archs "$obj") || exit 1
				[ -n "$archs" ] || exit 1
				case " $archs " in
				*" $arch "*) nm -arch "$arch" -Au "$obj" || exit 1 ;;
				esac
			done
		' _ "$arch" {} + > "$t/imports" &&
			nm -arch "$arch" -Au "$static" >> "$t/imports"; then
			grep -E ' _mach_msg(_overwrite)?_trap$' "$t/imports"
			grep -q '/mach_msg\.c\.o: _mach_msg2_trap$' "$t/imports" || echo "mach_msg.c.o does not import _mach_msg2_trap"
		else
			echo "nm or lipo failed"
		fi
	} > "$t/traps"
	result "(b) $label: no object sends through a legacy trap" "$t/traps"

	# (c)
	nm -arch $arch -gUj "$lib" | LC_ALL=C sort > "$t/exports"
	diff "$here/exports-$arch.txt" "$t/exports" > "$t/exports.diff"
	result "(c) $label: export list" "$t/exports.diff"

	# (d) no thread register is written, and the TSD is only reached through the key slot
	# llvm-objdump starts over at each symbol; a listing that runs on loses the label and first instruction of a function
	# to the padding before it
	ditto --arch $arch "$lib" "$t/slice" && xcrun objdump -d --no-show-raw-insn "$t/slice" |
		sed -e 's/^[0-9a-f]* <\(.*\)>:$/\1:/' -e 's/^ *//' > "$t/disassembly"
	awk '/^__thread_set_tsd_base:/ { inside = 1; next } /^[^0-9a-f]/ { inside = 0 } inside' "$t/disassembly" > "$t/setter"
	{
		[ -s "$t/setter" ] || echo "__thread_set_tsd_base is missing"
		grep -wE 'svc|syscall|sysenter|bl|callq' "$t/setter" | sed 's/^/trap or call in __thread_set_tsd_base: /'
		if [ $arch = arm64 ]; then
			grep -q 'TPIDRRO_EL0' "$t/disassembly" || echo "nothing reads TPIDRRO_EL0"
			# a caller of _os_cpu_number() reads TPIDR_EL0 and needs an exception here
			grep -E 'TPIDR_EL0|msr[[:space:]]+TPIDR' "$t/disassembly"
			# the machine-dependent trap, number 0x80000000 in x16, sets the thread register; a number built in another
			# register or loaded from memory is not seen here
			grep -E '[[:space:]][wx]16,.*#-?0x80000000([^0-9a-f]|$)' "$t/disassembly" | sed 's/^/machine-dependent trap: /'
		else
			grep -q '%gs:' "$t/disassembly" || echo "nothing reads the slot through %gs"
			grep '%gs:' "$t/disassembly" | grep -vE '%gs:\(%r[a-z0-9]+\)'
			grep -E 'wrgsbase|swapgs|,[[:space:]]*%gs([[:space:]]|$)' "$t/disassembly" | sed 's/^/write of gs: /'
			# gs-relative memory is the destination, so written, in the setter's store into the slot alone
			awk '/^[^0-9a-f]/ { name = $0 } /%gs:\([^)]*\)[[:space:]]*(#.*)?$/ && name != "__thread_set_tsd_base:" { print "write through gs in " name $0 }' "$t/disassembly"
			# the machine-dependent call that sets the thread register
			grep -E '\$0x3000003([^0-9a-f]|$)' "$t/disassembly"
		fi
	} > "$t/registers"
	result "(d) $label: thread registers and TSD accesses" "$t/registers"

	# (g)
	{ vtool -arch $arch -show-build "$lib"; otool -arch $arch -l "$static"; } | awk '$1 == "minos" { print $2 }' | sort -u > "$t/minos"
	echo "$pinned" | diff - "$t/minos" > "$t/minos.diff"
	result "(g) $label: minimum macOS version $pinned" "$t/minos.diff"

}

# (i) the send path: check_messages ARCH LIBRARY LABEL LOG, with the program built for ARCH
# The hardened runtime makes a send through a legacy trap fatal on x86_64 too; the entitlements keep the insertion of
# the library allowed.
check_messages() {
	t=$build/$1/test
	( DYLD_INSERT_LIBRARIES="$2" "$t/msg-smoke" "$2"; exit $? ) > "$t/$4" 2>&1
	status=$?
	if [ $status = 0 ]; then
		pass "(i) $3: mach_msg cases"
	else
		fail "(i) $3: mach_msg cases (exit $status)"
		show "$t/$4"
	fi
}

# (e) of a build: check_headers DIRECTORY LABEL
check_headers() {
	out=$1
	label=$2
	t=$1/test
	# (e) Darwin objects take no header from an SDK of the machine: only the tree's and the compiler's own. Links are
	# followed, so that a directory of the tree replaced by one of an SDK does not pass.
	ninja -C "$out" -t deps > "$t/deps"
	(cd "$out" && awk -v src="$src/" -v build="$build/" '
		/^[^ ]/ { object = $1; next }
		NF == 0 || object ~ /migcom\.dir/ { next }
		{
			sub(/^ +/, "")
			count++
			if (!($0 in real)) {
				command = "realpath \"" $0 "\""
				real[$0] = $0
				command | getline real[$0]
				close(command)
			}
			path = real[$0]
			if (index(path, src) != 1 && index(path, build) != 1 && path !~ /\/lib\/clang\/[^\/]+\/include\//)
				print object " " path
		}
		END { if (count < 100) print "no dependencies recorded" }' "$t/deps") > "$t/headers"
	result "(e) $label: headers" "$t/headers"
}

for arch in arm64 x86_64; do
	out=$build/$arch

	# (a) a plain ninja
	if build_for $arch "$out"; then
		pass "(a) $arch: configure and plain ninja"
	else
		fail "(a) $arch: configure and plain ninja (checks (b) to (g) of $arch not run)"
		build_errors "$out"
		continue
	fi
	check_slice $arch "$out" $arch
	check_headers "$out" $arch
	lib=$out/$libdir/libsystem_kernel_firstpass.dylib
	t=$out/test

	# (f)
	cc="cc -arch $arch -mmacosx-version-min=$pinned"
	host="$cc -DDARLING -DDARLING_HOST_XNU -I$src/src/external/xnu/libsyscall"
	printf '%s\n' '#include <stdbool.h>' '#include <os/thread_self_restrict.h>' \
		'bool f(void) { os_thread_self_restrict_rwx_to_rw(); os_thread_self_restrict_rwx_to_rx(); return os_thread_self_restrict_rwx_is_supported(); }' > "$t/restrict.c"
	if $host -c "$t/restrict.c" -o "$t/restrict.o" > "$t/restrict.log" 2>&1; then
		pass "(f) $arch: os_thread_self_restrict macros compile"
	else
		fail "(f) $arch: os_thread_self_restrict macros compile"
		head -5 "$t/restrict.log" | sed 's/^/    /'
	fi

	if ! $cc -O0 "$here/tsd-smoke.c" -o "$t/tsd-smoke" > "$t/smoke.log" 2>&1 ||
			! $cc -O0 -DOWN_OFFSET "$here/tsd-smoke.c" -o "$t/tsd-smoke-own" >> "$t/smoke.log" 2>&1; then
		fail "(f) $arch: build of the smoke program"
		head -10 "$t/smoke.log" | sed 's/^/    /'
		continue
	fi
	if ! arch -$arch /usr/bin/true > /dev/null 2>&1; then
		if [ "$(uname -m)" = $arch ]; then
			fail "(f) $arch: this machine cannot run its own architecture"
			continue
		fi
		if [ $arch = x86_64 ]; then why="Rosetta is missing"; else why="this machine cannot run it"; fi
		echo "SKIP (f) $arch: THE $arch PROGRAMS WERE NOT RUN, $why" >&2
		skipped="$skipped $arch"
		continue
	fi
	# inserted, the library's calls of its own functions reach them and not the host's
	( DYLD_INSERT_LIBRARIES="$lib" "$t/tsd-smoke" "$lib" run; exit $? ) > "$t/run.log" 2>&1
	status=$?
	if [ $status = 0 ]; then
		pass "(f) $arch: stubs, errno, fork and vfork with the TSD in a key slot"
	else
		fail "(f) $arch: smoke program exited with $status"
		show "$t/run.log"
	fi
	( "$t/tsd-smoke-own" "$lib" run; exit $? ) > "$t/own.log" 2>&1
	status=$?
	if [ $status = 0 ]; then
		pass "(f) $arch: setter and readers agree on the program's own definition of the offset"
	else
		fail "(f) $arch: program's own definition of the offset: exit $status"
		show "$t/own.log"
	fi
	for mode in wrong-slot unset-offset empty-slot; do
		( DYLD_INSERT_LIBRARIES="$lib" "$t/tsd-smoke" "$lib" $mode; exit $? ) > "$t/$mode.log" 2>&1
		status=$?
		# SIGBUS or SIGSEGV, after the program reached the access
		if { [ $status = 138 ] || [ $status = 139 ]; } && grep -qx armed "$t/$mode.log"; then
			pass "(f) $arch: $mode crashes"
		else
			fail "(f) $arch: $mode gave status $status, not a crash at the guest call"
		fi
	done

	cat > "$t/entitlements.plist" <<'END'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>com.apple.security.cs.allow-dyld-environment-variables</key><true/>
<key>com.apple.security.cs.disable-library-validation</key><true/>
</dict></plist>
END
	# signing a file again in place can get it killed (137)
	rm -f "$t/msg-smoke"
	if $cc -O0 "$here/msg-smoke.c" -o "$t/msg-smoke" > "$t/messages.log" 2>&1 &&
			codesign -f -s - -o runtime --entitlements "$t/entitlements.plist" "$t/msg-smoke" >> "$t/messages.log" 2>&1; then
		check_messages $arch "$lib" $arch messages.log
	else
		fail "(i) $arch: build of the message program"
		head -10 "$t/messages.log" | sed 's/^/    /'
	fi

	if [ $arch = arm64 ]; then
		# _os_cpu_number() has no caller in this library yet: compare it with the system's answer, on as many threads as
		# there are CPUs, so that they spread and a constant answer cannot agree with it
		cat > "$t/cpu.c" <<'END'
#include <os/tsd.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#define SAMPLES 100000
static _Atomic long same, seen[64];
static void* sample(void* arg)
{
	for (int i = 0; i < SAMPLES; i++) {
		size_t n = 0;
		unsigned before = _os_cpu_number();
		pthread_cpu_number_np(&n);
		same += before == n || _os_cpu_number() == n;
		seen[before % 64] = 1;
	}
	return arg;
}
int main(void)
{
	alarm(600); /* a defect must not hang the test */
	long threads = sysconf(_SC_NPROCESSORS_ONLN), values = 0;
	pthread_t thread[64];
	if (threads > 64)
		threads = 64;
	for (long i = 0; i < threads; i++)
		pthread_create(&thread[i], NULL, sample, NULL);
	for (long i = 0; i < threads; i++)
		pthread_join(thread[i], NULL);
	for (int i = 0; i < 64; i++)
		values += seen[i];
	printf("%ld of %ld samples agree, %ld values\n", (long)same, threads * SAMPLES, values);
	return !(same >= threads * SAMPLES / 100 * 95 && values >= 2);
}
END
		if $host "$t/cpu.c" -o "$t/cpu" > "$t/cpu.log" 2>&1 && "$t/cpu"; then
			pass "(f) $arch: _os_cpu_number matches pthread_cpu_number_np"
		else
			fail "(f) $arch: _os_cpu_number matches pthread_cpu_number_np (measured on macOS 26.1; another version may keep the number elsewhere)"
			head -5 "$t/cpu.log" | sed 's/^/    /'
		fi
	fi
done

# (h) both architectures in one build: each slice as the build for it alone, without running them again
out=$build/both
if build_for 'x86_64;arm64' "$out"; then
	pass "(h) both: configure and plain ninja"
	for file in libsystem_kernel_firstpass.dylib libsystem_kernel_static64.a; do
		lipo -archs "$out/$libdir/$file" | tr ' ' '\n' | LC_ALL=C sort > "$out/test/slices"
		printf '%s\n' arm64 x86_64 | diff - "$out/test/slices" > "$out/test/slices.diff"
		result "(h) both: slices of $file" "$out/test/slices.diff"
	done
	for arch in arm64 x86_64; do
		check_slice $arch "$out" "both, $arch slice"
		case " $skipped " in
		*" $arch "*) ;;
		*) [ ! -x "$build/$arch/test/msg-smoke" ] ||
			check_messages $arch "$out/$libdir/libsystem_kernel_firstpass.dylib" "both, $arch slice" messages-both.log ;;
		esac
	done
	check_headers "$out" both
else
	fail "(h) both: configure and plain ninja"
	build_errors "$out"
fi

if [ -n "$skipped" ]; then
	echo "NOT RUN ON THIS MACHINE:$skipped" >&2
fi
if [ $failed = 0 ]; then
	echo "host-xnu: all checks that ran passed"
else
	echo "host-xnu: FAILED"
fi
exit $failed
