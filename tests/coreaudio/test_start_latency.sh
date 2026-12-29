#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel
#
# tests/coreaudio/test_start_latency.sh <bin-dir> <arch>
# Runs test_start_latency inside Darling against a null sink of its own, records the sink's monitor and checks that
# the tone is heard within 0.25 s of AudioOutputUnitStart. Works with PulseAudio and with pipewire-pulse; the
# default sink is put back afterwards. Needs test_start_latency_<arch> in <bin-dir>, built with
#   guest-cc.sh -a <arch> -o <bin-dir>/test_start_latency_<arch> tests/coreaudio/test_start_latency.c \
#       -framework AudioToolbox -framework AudioUnit -framework CoreAudio
#
# The monitor is read with a short latency, and has to be: an idle module-null-sink that nothing reads that way
# renders up to two seconds ahead, and a new stream waits for that time to pass. A sound card does not do that.
set -u
BIN=$(cd "${1:?usage: test_start_latency.sh <bin-dir> <arch>}" && pwd)
ARCH=${2:?usage: test_start_latency.sh <bin-dir> <arch>}
SINK=darling-test-start-sink
OLD_SINK=$(pactl get-default-sink)
MODULE=$(pactl load-module module-null-sink sink_name=$SINK) || exit 1
cleanup() {
	pactl unload-module "$MODULE"
	pactl set-default-sink "$OLD_SINK"
}
trap cleanup EXIT
pactl set-default-sink $SINK

python3 -I - "$SINK.monitor" "/Volumes/SystemRoot$BIN/test_start_latency_$ARCH" <<'PY'
import array, os, subprocess, sys, threading, time

RATE, LIMIT = 44100, 0.25
recorder = subprocess.Popen(["parec", "--latency-msec=10", "-d", sys.argv[1], "--format=s16le",
                             "--rate=%d" % RATE, "--channels=1", "--raw"], stdout=subprocess.PIPE, bufsize=0)
onsets = []

def listen():
    quiet, rest = RATE, b""
    while True:
        chunk = os.read(recorder.stdout.fileno(), 65536)
        if not chunk:
            return
        now = time.time()
        chunk = rest + chunk
        whole = len(chunk) // 2 * 2
        rest = chunk[whole:]
        samples = array.array("h", chunk[:whole])
        for i, value in enumerate(samples):
            if abs(value) <= 1000:
                quiet += 1
                continue
            if quiet > RATE // 2:
                onsets.append(now - (len(samples) - i) / RATE)
            quiet = 0

listener = threading.Thread(target=listen)
listener.start()
try:
    time.sleep(1)
    guest = subprocess.run([os.environ.get("DARLING", "darling"), "shell", sys.argv[2]], stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, universal_newlines=True, timeout=60)
    time.sleep(1)
finally:
    recorder.kill()
    listener.join()

print(guest.stdout, end="")
starts = [float(line.split()[1]) for line in guest.stdout.splitlines() if line.startswith("start ")]
failed = guest.returncode != 0 or len(starts) != 2
for number, start in enumerate(starts):
    # the recording and the guest's clock may differ by a few milliseconds either way
    heard = [onset - start for onset in onsets if -0.1 < onset - start < 2.3]
    ok = bool(heard) and heard[0] < LIMIT
    print("%s: round %d: %s" % ("ok" if ok else "FAIL", number,
                                "heard %.3f s after the start" % heard[0] if heard else "not heard"))
    failed |= not ok
print("test_start_latency: %s" % ("FAIL" if failed else "OK"))
sys.exit(1 if failed else 0)
PY
status=$?
darling shutdown >/dev/null 2>&1
exit $status
