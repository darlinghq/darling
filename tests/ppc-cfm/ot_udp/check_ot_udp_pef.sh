#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the Open Transport UDP fixture (gen_pef.py) through the installed LaunchCFMApp on both ppc cores. Needs a Darling with ppc in
# DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set). Uses loopback UDP port 27963.
#
#   check_ot_udp_pef.sh <output directory>
set -eu
HERE=$(dirname "$(realpath "$0")")
OUT=$(realpath -m "$1")
mkdir -p "$OUT"
python3 -I "$HERE/gen_pef.py" "$OUT/ot_udp.pef"
GUEST="/Volumes/SystemRoot$OUT/ot_udp.pef"
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
fail=0

for core in interpreter jit; do
	st=0
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env $LAUNCH "$GUEST" </dev/null > "$OUT/$core.bin" 2> "$OUT/$core.err" || st=$?
	[ $st = 0 ] && { python3 -I - "$OUT/$core.bin" "$HERE" <<'PY' || st=1; }
import struct, sys
sys.path.insert(0, sys.argv[2])
import gen_pef
d = open(sys.argv[1], "rb").read()
names = gen_pef.RESULTS
if len(d) < 4 * len(names):
	print("short output: %d bytes" % len(d)); sys.exit(1)
w = dict(zip(names, struct.unpack(">%di" % len(names), d[:4 * len(names)])))
u = lambda name: w[name] & 0xFFFFFFFF
NO_DATA, NO_UDERR, MORE, DATA, BOUND = -3162, -3164, 1, 4, 0x20000001
checks = [
	("InitOpenTransport", w["init"] == 0),
	("two udp endpoints", w["ep_a"] != 0 and w["ep_b"] != 0 and w["err_a"] == 0 and w["err_b"] == 0),
	("they do not block", w["nonblock_a"] == 0 and w["nonblock_b"] == 0),
	("broadcast is negotiated and read back", w["opt_set"] == 0 and w["opt_get"] == 0 and w["opt_value"] == 1),
	("bind to a port and to any port", w["bind_b"] == 0 and w["bind_a"] == 0 and w["port_a"] != 0),
	("nothing to receive is kOTNoDataErr, and OTLook reports nothing", w["empty"] == NO_DATA and w["look_empty"] == 0),
	("\"127.0.0.1:port\" resolves", w["resolve"] == 0 and w["resolved_port"] == gen_pef.PORT),
	("a datagram arrives", w["send"] == 0 and w["look_data"] == DATA and w["receive"] == 0 and w["length"] == 5 and u("word") == 0x68656C6C),
	("with the sender's address", u("sender_host") == 0x7F000001 and w["sender_port"] == w["port_a"]),
	("a datagram longer than the buffer is cut with T_MORE", w["send_long"] == 0 and w["receive_part"] == 0
		and w["part_length"] == gen_pef.PART and w["part_flags"] & MORE),
	("and the rest comes next, without an address", w["receive_rest"] == 0 and w["rest_length"] == gen_pef.LONG - gen_pef.PART
		and not w["rest_flags"] & MORE and w["rest_addr_length"] == 0 and w["receive_after"] == NO_DATA),
	("no unit data error is waiting", w["uderr"] == NO_UDERR),
	("a notifier given as a transition vector runs", w["notify_install"] == 0 and w["notify_async"] == 0 and w["notify_bind"] == 0 and w["notify_code"] == BOUND),
	("shutdown", w["unbind_a"] == 0 and w["unbind_b"] == 0 and w["close_a"] == 0 and w["close_b"] == 0 and w["close_ot"] == 0),
]
bad = 0
for what, ok in checks:
	if not ok:
		print("FAIL: " + what); bad += 1
print("busy port: %d (port %d); interface: %d, %08x" % (w["busy"], w["busy_port"] & 0xFFFF, w["interface"], u("interface_address")))
if bad:
	print(w)
sys.exit(1 if bad else 0)
PY
	if [ $st = 0 ]; then echo "PASS: $core: Open Transport UDP"; else echo "FAIL: $core: Open Transport UDP (exit $st)"; fail=1; fi
done
exit $fail
