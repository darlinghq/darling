#!/bin/bash
# Copyright (C) 2026 Darling developers
#
# Runs hal_latency against a session started by `session.sh start <dir> audio|native`, while it records the
# null sink and reads the quantum the sink runs at:
#   hal_latency.sh <session dir> <guest program>
set -u
dir=$(realpath "${1:?usage: hal_latency.sh <session dir> <hal_latency binary>}")
program=${2:?usage: hal_latency.sh <session dir> <hal_latency binary>}
export XDG_RUNTIME_DIR=$dir
unset PIPEWIRE_REMOTE
out=$dir/hal_latency.out heard=$dir/hal_latency.heard quantum=$dir/hal_latency.quantum
: > "$quantum"

# "HEARD <wall clock>" for each click and "GAP <wall clock>" for each stretch of digital silence. The recorder asks for the stock quantum, so that it
# does not make the graph faster than the program does.
python3 - > "$heard" <<'PY' &
import array, os, subprocess, time
p = subprocess.Popen(['pw-record', '--target', 'pwt-null-sink', '-P', '{ stream.capture.sink=true }', '--latency', '1024',
    '--rate', '48000', '--channels', '2', '--format', 's16', '--raw', '-'], stdout=subprocess.PIPE)
quiet, rest, silent = 48000, b'', 0
try:
    while True:
        b = os.read(p.stdout.fileno(), 65536); now = time.time()
        if not b: break
        b = rest + b; n = len(b) // 4 * 4; rest = b[n:]; a = array.array('h', b[:n]); frames = len(a) // 2
        for i in range(frames):
            if abs(a[2 * i]) > 1000:
                if quiet >= 9600: print(f'HEARD {now - (frames - i) / 48000:.6f}', flush=True)
                quiet = 0
            else: quiet += 1
            if abs(a[2 * i]) < 8:
                silent += 1
                if silent == 64: print(f'GAP {now - (frames - i + 63) / 48000:.6f}', flush=True)
            else: silent = 0
finally:
    p.kill()
PY
recorder=$!
trap 'pkill -P $recorder; kill $recorder 2>/dev/null' EXIT
sleep 1
darling shell env XDG_RUNTIME_DIR="$dir" DBUS_SESSION_BUS_ADDRESS="unix:path=$dir/bus" "$program" > "$out" 2>&1 < /dev/null &
guest=$!
# darling is setuid root, so kill -0 cannot tell whether it still runs
while [ -n "$(jobs -rp | grep -x "$guest")" ]; do
	q=$(timeout 5 pw-top -b -n 2 | awk '$NF == "pwt-null-sink" { q = $3 } END { print q }')
	echo "$(date +%s.%N) $q" >> "$quantum"
done
wait $guest
rc=$?
sleep 0.5
cat "$out"
python3 - "$out" "$heard" "$quantum" <<'PY' || rc=1
import statistics, sys
out = [l.split() for l in open(sys.argv[1], errors='replace')]
phases = [(int(l[2]), float(l[3])) for l in out if l[:1] == ['PHASE']]
ends = [t for _, t in phases[1:]] + [float(l[1]) for l in out if l[:1] == ['END']]
clicks = [float(l[1]) for l in out if l[:1] == ['CLICK']]
recorded = [l.split() for l in open(sys.argv[2])]
heard = [float(l[1]) for l in recorded if l[0] == 'HEARD']
gaps = [float(l[1]) for l in recorded if l[0] == 'GAP']
quanta = [(float(l.split()[0]), int(l.split()[1])) for l in open(sys.argv[3]) if len(l.split()) == 2]
if len(phases) != 4 or len(ends) != 4:
    sys.exit('FAIL: the program did not get through its four phases')
bad, delays = 0, []
for (size, start), end in zip(phases, ends):
    # the first two seconds leave the server time to change over (and one pw-top run its length)
    q = [n for t, n in quanta if start + 2 < t < end]
    d = [min(h - c for h in heard if h > c) for c in clicks if start + 1 < c < end - 0.5 and any(0 < h - c < 0.5 for h in heard)]
    delays.append(statistics.median(d) if d else None)
    print(f'size {size}: quantum {sorted(set(q))}, {len(d)} clicks heard, median {1000 * delays[-1] if d else -1:.1f} ms after the write')
    if not q or set(q) != {size} or len(d) < 3:
        bad = 1
# two quanta of 768 frames less are 32 ms at 48 kHz
if None in delays or delays[0] - delays[2] < 0.015 or delays[3] - delays[2] < 0.015:
    bad = 1
    print('the clicks do not arrive earlier with 256 frames than with 1024')
# the fourth phase goes from 256 back to 1024 frames while the sound plays
if any(phases[3][1] < t < phases[3][1] + 0.5 for t in gaps):
    bad = 1
    print('the sound is interrupted when the IO size grows')
sys.exit('FAIL' if bad else None)
PY
[ $rc = 0 ] && echo "PASS: quantum and clicks follow the IO size"
exit $rc
