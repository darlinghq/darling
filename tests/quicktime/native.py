#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build and execute the portable QuickTime edit and MOV regressions.

Used by CTest and directly: python3 tests/quicktime/native.py --sanitize.
No Darwin SDK, installation, prefix or network is used.
"""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import signal
import sys
import time
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--sanitize', action='store_true')
parser.add_argument('--self-test-timeout', action='store_true')
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
src = root / 'src/frameworks/QuickTime/src'
cc = shlex.split(os.environ.get('HOST_CC', shutil.which('clang') or 'cc'))
flags = ['-std=c11', '-O1', '-g', '-fno-omit-frame-pointer', '-I', str(src)]
if args.sanitize:
    flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all']

deadline = time.monotonic() + 105

def terminate(signum, frame):
    raise SystemExit(128 + signum)

signal.signal(signal.SIGTERM, terminate)

def run(argv, timeout=45):
    argv = list(map(str, argv))
    print(shlex.join(argv), flush=True)
    remaining = min(timeout, deadline - time.monotonic())
    if remaining <= 0:
        raise subprocess.TimeoutExpired(argv, timeout)
    child = subprocess.Popen(argv, start_new_session=True)
    try:
        rc = child.wait(timeout=remaining)
        if rc:
            raise subprocess.CalledProcessError(rc, argv)
    except BaseException:
        try:
            os.killpg(child.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        child.wait()
        raise

if args.self_test_timeout:
    start = time.monotonic()
    try:
        run([sys.executable, '-c', 'import time; time.sleep(30)'], 0.2)
    except subprocess.TimeoutExpired:
        if time.monotonic() - start > 5:
            raise SystemExit('timeout cleanup exceeded 5 seconds')
        print('QT_RUNNER_TIMEOUT_SELFTEST=PASS', flush=True)
        sys.exit(0)
    raise SystemExit('timeout was not enforced')

with tempfile.TemporaryDirectory(prefix='quicktime-tests-') as directory:
    temp = Path(directory)
    common = [src/'qt_edits.c', src/'qt_mov_probe.c', src/'qt_mov_writer.c']
    edits = temp/'edits'
    # Failure injection is test-only; it never changes the framework allocator.
    run(cc + flags + ['-DQT_ALLOC_FAILURES', root/'tests/src/quicktime_track_edits.c',
                     *common, '-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free', '-o', edits])
    for case in ['terminal', 'rounding', 'imports', 'interesting', 'allocation']:
        run([edits, case])
    music = temp/'music'
    run(cc + flags + [root/'tests/src/quicktime_music_events.c', src/'qt_music_events.c', '-o', music])
    run([music])
    playback = temp/'playback'
    run(cc + flags + [root/'tests/src/quicktime_timeline_playback.c', src/'qt_timeline.c', '-o', playback])
    run([playback])
    writer = temp/'writer'
    run(cc + flags + ['-DPCM_NATIVE', root/'tests/src/quicktime_movie_writer.c',
                     src/'qt_mov_probe.c', src/'qt_mov_writer.c', '-o', writer])
    run([writer])

    time_records = temp/'time_records'
    run(cc + flags + ['-DQT_TIME_MATH_NATIVE',
                     root/'tests/src/quicktime_time_records.c',
                     '-o', time_records])
    run([time_records])

    samples = temp/'samples'
    run(cc + flags + [root/'tests/src/quicktime_mov_samples.c',
                     src/'qt_mov_probe.c', '-o', samples])
    run([samples])
