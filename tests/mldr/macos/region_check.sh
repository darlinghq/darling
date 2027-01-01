# SPDX-License-Identifier: GPL-3.0-only
# The lldb part of the guests' region checks (x86guest, i386guest, ppcguest), to be sourced. The listing goes to
# regions.py. A check is skipped only when lldb itself says that the attach was not permitted; anything else fails.
# The refusal text is debugserver's (LLVM, lldb/tools/debugserver/source/RNBRemote.cpp, the vAttach reply), which lldb
# prints after "error: attach failed: " (lldb/source/Commands/CommandObjectProcess.cpp).
REGION=""

region_lldb() { # PID OUT [more lldb commands...]: REGION=listed or skipped; returns 1 with a FAIL line
	local pid="$1" out="$2" rc=0 denied
	shift 2
	REGION=""
	perl -e 'alarm shift; exec @ARGV' "${REGION_LIMIT:-60}" lldb --batch -p "$pid" -o "memory region --all" -o "image list" "$@" -o "detach" \
		< /dev/null 2> "$out/lldb.err" > "$out/lldb.out" || rc=$?
	grep -E '^\[0x' "$out/lldb.out" > "$out/regions.txt" || true
	if [ "$rc" = 142 ]; then echo "FAIL: region check: lldb did not finish within ${REGION_LIMIT:-60} s"; return 1; fi
	if [ -s "$out/regions.txt" ]; then REGION=listed; return 0; fi
	denied="$(cat "$out/lldb.err" "$out/lldb.out" | grep -E '^error: attach failed: .*Not allowed to attach to process' | head -n 1)" || true
	if [ -n "$denied" ]; then
		echo "  SKIPPED: region check, lldb was not permitted to attach: $denied"
		REGION=skipped
		return 0
	fi
	cat "$out/lldb.err"
	echo "FAIL: region check: no region listing (lldb exit status $rc)"
	return 1
}

region_end() { # NAME: the last line of a suite
	if [ "$REGION" = listed ]; then echo "$1 OK"; else echo "$1 OK except the skipped region check"; fi
}
