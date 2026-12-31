#!/bin/sh
# Usage: sh tests/host-xnu/probes.sh BUILD_DIR [PROBE...]
# Shows that tests/host-xnu/run.sh can fail: each probe breaks one thing, runs the test and expects the check it is
# named after to be red. The source tree is only read: each run works on a copy in a new directory of its own in BUILD_DIR,
# which is kept for its logs. BUILD_DIR must be outside the tree or under its build-macos/. The probe "guard" checks
# this script's own refusals to write outside the copy and into the tree.
# No probe puts the vfork system call back into the x86_64 vfork: under Rosetta it works, so that check can turn red on
# an Intel machine only.
set -u
unset CDPATH
src=$(cd "$(dirname "$0")/../.." && pwd -P)
[ $# -gt 0 ] || { echo "usage: $0 BUILD_DIR [PROBE...]" >&2; exit 2; }

# May DIRECTORY, which need not exist yet, be used? Not when it is in the tree and not under its build-macos/.
# Compared by device and inode, so that neither a link nor another spelling of a name gets past.
allowed() {
	path=$1
	case $path in /*) ;; *) path=$PWD/$path ;; esac
	below=
	while [ ! -d "$path" ]; do
		name=${path##*/}
		# what mkdir would make of ".." there is not known yet
		[ "$name" != .. ] || return 1
		[ -z "$name" ] || [ "$name" = . ] || below=$name
		path=${path%/*}
		path=${path:-/}
	done
	# -P: ".." after a link is what mkdir takes it for
	path=$(cd -P "$path" && pwd -P) || return 1
	while :; do
		[ ! "$path" -ef "$src/build-macos" ] || return 0
		if [ "$path" -ef "$src" ]; then
			[ "$below" = build-macos ]
			return
		fi
		[ "$path" != / ] || return 0
		below=${path##*/}
		path=${path%/*}
		path=${path:-/}
	done
}

# before anything is created
allowed "$1" || { echo "$1 is in the tree that is copied: use a directory under build-macos/" >&2; exit 2; }
mkdir -p "$1" && build=$(cd -P "$1" && pwd -P) || exit 2
shift
probes=${*:-guard a b b-arm64-missing c d-setter d-tsd d-machdep d-trap d-gs f-vfork f-lseek f-pipe f-time f-fork-pid f-unset f-got f-host-symbol f-cpu g h e-missing e-sdk \
	m-drop-any m-mq m-kobject m-legacy m-reread m-send-retry m-rcv-retry m-vector m-descriptors m-timeout m-vector-data m-notify m-voucher m-cast m-vector-reread m-restart-descriptors m-flags m-rcv-once \
	m-limit m-vector-limit m-trailer m-large m-vector-receive m-internal-restart m-internal-timeout m-retry-timeout m-class}
for probe in $probes; do
	case $probe in
	guard | a | b | b-arm64-missing | c | d-setter | d-tsd | d-machdep | d-trap | d-gs | f-vfork | f-lseek | f-pipe | f-time | f-fork-pid | \
	f-unset | f-got | f-host-symbol | f-cpu | g | h | e-missing | e-sdk | \
	m-drop-any | m-mq | m-kobject | m-legacy | m-reread | m-send-retry | m-rcv-retry | m-vector | m-descriptors | m-timeout | m-vector-data | m-notify | m-voucher | m-cast | \
	m-vector-reread | m-restart-descriptors | m-flags | m-rcv-once | \
	m-limit | m-vector-limit | m-trailer | m-large | m-vector-receive | m-internal-restart | m-internal-timeout | m-retry-timeout | m-class) ;;
	*) echo "unknown probe $probe" >&2; exit 2 ;;
	esac
done
# only this new directory is ever removed from
build=$(mktemp -d "$build/probes.XXXXXX") || exit 2
echo "working in $build"
copy=$build/source
xnu=src/external/xnu

clone() {
	rm -rf "${copy:?}" &&
		mkdir "$copy" || exit 2
	for entry in "$src"/* "$src"/.[!.]*; do
		case ${entry##*/} in
		build-macos | .git | .worktrees) continue ;;
		esac
		# -c shares the blocks with the original where the file system can
		cp -cR "$entry" "$copy/" || exit 2
	done
	copy_real=$(realpath "$copy") || exit 2
}

# Is what PATH really names in the copy? A link there, which cp keeps as a link, can lead back into the tree.
inside() {
	real=$(realpath "$1") || return 1
	case $real/ in "$copy_real"/*) return 0 ;; esac
	echo "refusing to write to $1: it is $real, outside the copy" >&2
	return 1
}

# put back, in the copy, what the last probe changed there
changed=
replaced=
reset() {
	if [ -n "$replaced" ]; then
		clone
		replaced=
		changed=
	fi
	[ -n "$changed" ] || return 0
	# without -p: the new time stamp makes ninja rebuild what saw the broken file
	inside "$copy/$changed" && cp "$src/$changed" "$copy/$changed" || exit 2
	changed=
}

# edit FILE PERL_EXPRESSION, applied to the whole file of the copy at once; fails when nothing changed
edit() {
	inside "$copy/$1" || return 1
	changed=$1
	perl -0pi -e "$2" "$copy/$1"
	! cmp -s "$src/$1" "$copy/$1"
}

clone
failed=0
for probe in $probes; do
	dir=$build/tree
	applied=yes
	why=
	reset
	case $probe in
	guard)
		ok=yes
		# a directory of the copy that is a link to one outside it: nothing is written through it
		mkdir "$build/outside" && echo before > "$build/outside/host_xnu.cmake" || exit 2
		rm -rf "${copy:?}/cmake" && ln -s "$build/outside" "$copy/cmake" || exit 2
		replaced=yes
		! edit cmake/host_xnu.cmake 's/before/after/' 2>/dev/null || ok=
		(changed=cmake/host_xnu.cmake replaced=; reset) 2>/dev/null && ok=
		[ "$(cat "$build/outside/host_xnu.cmake")" = before ] || ok=
		# no directory is made in the tree, however it is spelled; the unknown probe stops a run that is not refused
		upper=$(printf %s "$src" | tr a-z A-Z)
		for tree in "$src" "$upper"; do
			[ -d "$tree" ] || continue
			sh "$src/tests/host-xnu/probes.sh" "$tree/tests/refused-probe" unknown > /dev/null 2>&1
			if [ -e "$src/tests/refused-probe" ]; then
				rmdir "$src/tests/refused-probe"
				ok=
			fi
		done
		allowed "$src/build-macos/not-there" || ok=
		! allowed "$src/build-macos/not-there/../../tests" || ok=
		ln -s "$src/tests/host-xnu" "$build/link" || exit 2
		! allowed "$build/link/../refused-probe" || ok=
		if [ -n "$ok" ]; then
			echo "PROBE guard: refused as expected"
		else
			echo "PROBE guard: DID NOT REFUSE"
			failed=1
		fi
		continue ;;
	a) expect='\(a\)'
		edit $xnu/libsyscall/mach/mach_init.c 's/#if defined\(DARLING\) && !defined\(DARLING_HOST_XNU\)\n(#include <darling)/#ifdef DARLING\n$1/' || applied= ;;
	b) expect='\(b\)'
		edit $xnu/osfmk/mach/arm/syscall_sw.h 's/#if defined\(DARLING\) && !defined\(DARLING_HOST_XNU\)/#ifdef DARLING/' || applied= ;;
	b-arm64-missing) expect='\(b\) both, arm64 slice: no object sends through a legacy trap' why='mach_msg\.c\.o does not import _mach_msg2_trap'
		# drop _mach_msg2_trap from arm64 mach_msg.c.o only, keeping x86_64 and the build intact
		edit $xnu/libsyscall/mach/mach_msg.c 's/(static mach_msg_return_t\nmach_msg2_restart\()/#ifdef __arm64__\n#define mach_msg2_trap(a,b,c,d,e,f,g,h) ((void)(a),(void)(b),(void)(c),(void)(d),(void)(e),(void)(f),(void)(g),(void)(h), MACH_SEND_INVALID_DEST)\n#endif\n$1/' || applied= ;;
	c) expect='\(c\)'
		edit $xnu/darling/src/libsystem_kernel/CMakeLists.txt 's/\t\t\t\$\{libsyscall_pre1050_objects\}\n(\t\t\t\$<TARGET_OBJECTS:libsyscall_dynamic>\n\t\tDEPENDENCIES)/$1/' || applied= ;;
	d-setter) expect='\(d\)'
		edit $xnu/gen/bsdsyscalls/custom.S 's/#ifdef DARLING_HOST_XNU/#ifdef NOT_DEFINED/g' || applied= ;;
	d-tsd) expect='\(d\) x86_64'
		# x86_64 goes back to the direct %gs accessors
		edit $xnu/libsyscall/os/tsd.h 's/#if defined\(DARLING_HOST_XNU\)\n\n/#if defined(DARLING_HOST_XNU) && defined(__arm64__)\n\n/' || applied= ;;
	d-machdep) expect='\(d\) x86_64'
		# the number of the call that sets the thread register, in a function of its own
		edit $xnu/gen/bsdsyscalls/custom.S 's/(\t\.globl __thread_set_tsd_base\n__thread_set_tsd_base:\n#ifdef DARLING_HOST_XNU\n\t\/\/ Store the guest base in the launcher.s host pthread key slot; gs)/__probe:\n\tmovl\t\$0x3000003, %eax\n\tret\n$1/' || applied= ;;
	d-gs) expect='\(d\) x86_64'
		edit $xnu/gen/bsdsyscalls/custom.S 's/(\t\.globl __thread_set_tsd_base\n__thread_set_tsd_base:\n#ifdef DARLING_HOST_XNU\n\t\/\/ Store the guest base in the launcher.s host pthread key slot; gs)/__probe:\n\tmovq\t%rdi, %gs:(%rax)\n\tret\n$1/' || applied= ;;
	d-trap) expect='\(d\) arm64' why='machine-dependent trap'
		# the trap that sets the thread register, away from the setter
		edit $xnu/libsyscall/mach/mach_init.c 's/(mach_init_doit\(void\)\n#endif\n\{\n)/$1#if defined(__arm64__)\n\t__asm__ volatile("mov x16, #0x80000000\\n svc #0x80" ::: "x16");\n#endif\n/' || applied= ;;
	f-lseek) expect='\(f\) .*smoke program' why='check failed .*g_lseek\(file'
		edit $xnu/gen/bsdsyscalls/___lseek.S 's/__SYSCALL\(___lseek, lseek, /__SYSCALL(___lseek, fsync, /g' || applied= ;;
	f-pipe) expect='\(f\) arm64: smoke program' why='check failed .*g_pipe'
		edit $xnu/gen/bsdsyscalls/___pipe.S 's/stp\t\tw0, w1, \[x9\]/str\t\tw0, [x9]/' || applied= ;;
	f-time) expect='\(f\) arm64: smoke program' why='check failed .*guest <= after'
		edit $xnu/libsyscall/wrappers/mach_absolute_time.S 's/(add\tx0, x0, x1\t+\/\/ Construct mach_absolute_time\n)/$1\tadd\tx0, x0, x0\n/' || applied= ;;
	f-fork-pid) expect='\(f\) arm64: smoke program' why='check failed .*seen == pid'
		# the arm64 child keeps the pid its parent has cached
		edit $xnu/gen/bsdsyscalls/___fork.S 's/\tstr\t\tw0, \[x9\]\t+\/\/ Clear cached current pid\n//' || applied= ;;
	f-vfork) expect='\(f\) arm64'
		edit $xnu/gen/bsdsyscalls/___vfork.S 's/\tb\t___fork\n/\tmov\tx16, #66\n\tsvc\t#0x80\n\tret\n/' || applied= ;;
	f-unset) expect='\(f\) .*unset-offset'
		# the old unset value: the read below the thread pointer goes through where memory is mapped
		edit $xnu/libsyscall/wrappers/host_tsd.c 's/= 1UL << 55;/= ~0UL;/' || applied= ;;
	f-got) expect='\(f\) .*own definition'
		# the setter reads the library's own copy of the offset, not the one the readers use
		edit $xnu/gen/bsdsyscalls/custom.S 's/\@GOTPCREL\(%rip\), %rax\n\tmovq\t\(%rax\), %rax/(%rip), %rax/; s/\@GOTPAGE\n\tldr\tx2, \[x2, ___darling_tsd_slot_offset\@GOTPAGEOFF\]\n\tldr\tx2, \[x2\]/\@PAGE\n\tldr\tx2, [x2, ___darling_tsd_slot_offset\@PAGEOFF]/' || applied= ;;
	f-host-symbol) expect='\(f\) .*smoke program'
		# the library no longer defines mach_absolute_time, which the host's libraries also export
		edit $xnu/libsyscall/CMakeLists.txt 's/wrappers\/mach_absolute_time\.S (wrappers\/host_tsd\.c\))/$1/' || applied= ;;
	f-cpu) expect='\(f\) .*_os_cpu_number'
		# Apple's arm64 code, which answers 0 on this kernel
		edit $xnu/libsyscall/os/tsd.h 's/#elif defined\(DARLING_HOST_XNU\) && defined\(__arm64__\)/#elif 0/' || applied= ;;
	h) expect='\(h\) both: slices'
		# a list of architectures gives the first one only
		edit cmake/host_xnu.cmake 's/(\nif \(DARLING_PPC\))/\nlist(GET DARLING_ARCHS 0 DARLING_ARCHS)$1/' || applied= ;;
	g) expect='\(g\)'
		edit cmake/host_xnu.cmake 's/ -mmacosx-version-min=\$\{CMAKE_OSX_DEPLOYMENT_TARGET\}//' || applied= ;;
	# the send path, checked by msg-smoke
	m-drop-any) expect='\(i\)' why='case a killed'
		edit $xnu/libsyscall/mach/mach_msg.c 's/\(uint32_t\)option \| MACH64_SEND_ANY;/(uint32_t)option;/' || applied= ;;
	m-mq) expect='\(i\)' why='case b killed'
		edit $xnu/libsyscall/mach/mach_msg.c 's/(\(uint32_t\)option \| MACH64_SEND_)ANY;/${1}MQ_CALL;/' || applied= ;;
	m-kobject) expect='\(i\)' why='case a killed'
		edit $xnu/libsyscall/mach/mach_msg.c 's/(\(uint32_t\)option \| MACH64_SEND_)ANY;/${1}KOBJECT_CALL;/' || applied= ;;
	m-legacy) expect='\(i\)' why='case a'
		edit $xnu/libsyscall/mach/mach_msg.c 's/(\tmach_msg_vector_t vector;\n\tvoid \*data = msg;\n)/$1\n\tif (option) {\n\t\treturn mach_msg_overwrite_trap(msg, option, send_size, rcv_size, rcv_name, timeout, notify, rcv_msg, 0);\n\t}\n/' || applied= ;;
	m-reread) expect='\(i\)' why='case e'
		edit $xnu/libsyscall/mach/mach_msg.c 's/if \(msg != NULL\) \{\n(\t+msgh_bits_and_send_size = )/if (0) {\n$1/' || applied= ;;
	m-send-retry) expect='\(i\)' why='case e'
		edit $xnu/libsyscall/mach/mach_msg.c 's/while \(mr == MACH_SEND_INTERRUPTED\)/while (0)/' || applied= ;;
	m-rcv-retry) expect='\(i\)' why='case f'
		edit $xnu/libsyscall/mach/mach_msg.c 's/\t\t\tif \(option64 & MACH_SEND_MSG\) \{\n[^\n]*\n\t\t\t\}\n\t\t\tmsgh_bits_and_send_size &= MSG2_LOW_HALF;\n//' || applied= ;;
	m-vector) expect='\(i\)' why='case c'
		edit $xnu/libsyscall/mach/mach_msg.c 's/if \(rcv_msg != NULL && \(option & MACH_RCV_MSG\)\)/if (0)/' || applied= ;;
	m-descriptors) expect='\(i\)' why='case g'
		edit $xnu/libsyscall/mach/mach_msg.c 's/desc_count = \(\(mach_msg_base_t \*\)msg\)->body\.msgh_descriptor_count;/desc_count = 0;/' || applied= ;;
	m-timeout) expect='\(i\)' why='case h'
		edit $xnu/libsyscall/mach/mach_msg.c 's/MSG2_WORD\(rcv_size, priority\), timeout\)/MSG2_WORD(rcv_size, priority), 0)/' || applied= ;;
	m-vector-data) expect='\(i\)' why='case i'
		edit $xnu/libsyscall/mach/mach_msg.c 's/vector\.msgv_data = [^\n]*;/vector.msgv_data = (mach_vm_address_t)(uintptr_t)rcv_msg;/' || applied= ;;
	m-notify) expect='\(i\)' why='case j'
		edit $xnu/libsyscall/mach/mach_msg.c 's/remote = notify;/remote = MACH_PORT_NULL;/' || applied= ;;
	m-voucher) expect='\(i\)' why='case k'
		edit $xnu/libsyscall/mach/mach_msg.c 's/MSG2_WORD\(voucher, id\)/MSG2_WORD(0, id)/' || applied= ;;
	m-cast) expect='\(i\)' why='case l'
		edit $xnu/libsyscall/mach/mach_msg.c 's/= \(uint32_t\)option \| MACH64_SEND_ANY;/= option | MACH64_SEND_ANY;/' || applied= ;;
	m-vector-reread) expect='\(i\)' why='case m'
		edit $xnu/libsyscall/mach/mach_msg.c 's/if \(option64 & MACH64_MSG_VECTOR\) \{/if (0) {/' || applied= ;;
	m-restart-descriptors) expect='\(i\)' why='case m'
		edit $xnu/libsyscall/mach/mach_msg.c 's/(\t+msgh_voucher_and_id = MSG2_WORD\(msg->msgh_voucher_port, msg->msgh_id\);\n)/$1\t\t\t\tdesc_count_and_rcv_name &= ~MSG2_LOW_HALF;\n/' || applied= ;;
	m-flags) expect='\(i\)' why='case f'
		edit $xnu/libsyscall/mach/mach_msg.c 's/if \(\(option & MACH_(SEND|RCV)_INTERRUPT\) == 0\)/if ((option & LIBMACH_OPTIONS) == 0)/g' || applied= ;;
	m-rcv-once) expect='\(i\)' why='case f'
		edit $xnu/libsyscall/mach/mach_msg.c 's/while \(mr == MACH_RCV_INTERRUPTED\)/if (mr == MACH_RCV_INTERRUPTED)/' || applied= ;;
	m-limit) expect='\(i\)' why='case n'
		edit $xnu/libsyscall/mach/mach_msg.c 's/MSG2_WORD\(rcv_size, priority\)/MSG2_WORD((option64 & MACH64_MSG_VECTOR) ? rcv_size : 4096, priority)/' || applied= ;;
	m-vector-limit) expect='\(i\)' why='case n'
		edit $xnu/libsyscall/mach/mach_msg.c 's/vector\.msgv_rcv_size = rcv_size;/vector.msgv_rcv_size = 4096;/' || applied= ;;
	m-trailer) expect='\(i\)' why='case n'
		edit $xnu/libsyscall/mach/mach_msg.c 's/= \(uint32_t\)option \| MACH64_SEND_ANY;/= ((uint32_t)option & ~0x0f000000u) | MACH64_SEND_ANY;/' || applied= ;;
	m-large) expect='\(i\)' why='case n'
		edit $xnu/libsyscall/mach/mach_msg.c 's/= \(uint32_t\)option \| MACH64_SEND_ANY;/= ((uint32_t)option & ~0x4u) | MACH64_SEND_ANY;/' || applied= ;;
	m-vector-receive) expect='\(i\)' why='case n'
		edit $xnu/libsyscall/mach/mach_msg.c 's/if \(rcv_msg != NULL && \(option & MACH_RCV_MSG\)\)/if (rcv_msg != NULL && (option & MACH_RCV_MSG) && (option & MACH_SEND_MSG))/' || applied= ;;
	m-internal-restart) expect='\(i\)' why='case e'
		edit $xnu/libsyscall/mach/mach_msg.c 's/return mach_msg2_restart\(data, option64, msgh_bits_and_send_size,/return mach_msg2_trap(data, option64, msgh_bits_and_send_size,/' || applied= ;;
	m-internal-timeout) expect='\(i\)' why='case h'
		edit $xnu/libsyscall/mach/mach_msg.c 's/(return mach_msg2_restart\(data, option64, msgh_bits_and_send_size,[^;]*rcv_size_and_priority), timeout\);/$1, 0);/' || applied= ;;
	m-retry-timeout) expect='\(i\)' why='case e'
		edit $xnu/libsyscall/mach/mach_msg.c 's/(\t\t\tmr = mach_msg2_trap\([^;]*rcv_size_and_priority), timeout\);/$1, 0);/' || applied= ;;
	m-class) expect='\(i\)' why='case d killed'
		edit $xnu/libsyscall/mach/mach_msg.c 's/return mach_msg2_restart\(data, option64, msgh_bits_and_send_size,/return mach_msg2_restart(data, option64 | MACH64_SEND_ANY, msgh_bits_and_send_size,/' || applied= ;;
	e-missing | e-sdk) expect='\(e\)'
		# the assembly files then find <architecture/...> in the SDK of the machine; a new build, as ninja does not
		# look for headers that did not exist before
		dir=$build/tree-$probe
		replaced=yes
		if ! inside "$copy/src/external"; then
			echo "PROBE $probe: refused"
			failed=1
			continue
		fi
		rm -rf "${dir:?}" "${copy:?}/src/external/architecture"
		if [ $probe = e-sdk ]; then
			ln -s "$(xcrun --show-sdk-path)/usr/include/architecture" "$copy/src/external/architecture"
		else
			mkdir "$copy/src/external/architecture"
		fi
		;;
	esac
	if [ -z "$applied" ]; then
		echo "PROBE $probe: the edit did not apply"
		failed=1
		continue
	fi
	sh "$copy/tests/host-xnu/run.sh" "$dir" > "$build/$probe.log" 2>&1
	status=$?
	if [ $status != 0 ] && EXPECT="^FAIL $expect" WHY="$why" awk '
		BEGIN { exp_re = ENVIRON["EXPECT"]; why_re = ENVIRON["WHY"]; in_blk = 0; ok = 0; matched = 0 }
		$0 ~ exp_re { matched = 1; in_blk = 1; if (why_re == "") ok = 1; next }
		in_blk && /^    / { if (why_re != "" && $0 ~ why_re) ok = 1; next }
		{ in_blk = 0 }
		END { exit !(matched && ok) }
	' "$build/$probe.log"; then
		echo "PROBE $probe: red as expected"
	else
		echo "PROBE $probe: DID NOT FAIL as expected (exit $status)"
		failed=1
	fi
	grep '^FAIL' "$build/$probe.log" | sed 's/^/    /'
done
exit $failed
