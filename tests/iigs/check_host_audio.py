#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel
"""What the sound of the Apple IIgs is like behind the Sound Manager: runs check_host_audio.c with a PulseAudio server of its own that has
only a null sink, records that, and checks the sounds one by one; then runs it again without any server.

check_host_audio.py [--keep FILE] <command that runs the guest program>

The server of the user is not touched. Exit status 77 if the host has no pulseaudio, parec and pacat."""
import argparse
import array
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

RATE = 44100
DOC_RATE = 26320
GUEST_ROOT = "/Volumes/SystemRoot"
failures = 0


def check(good, text):
    global failures
    failures += not good
    print(("ok      " if good else "FAILED  ") + text)


def environment(directory):
    """Without the audio servers of the user"""
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PULSE_", "PIPEWIRE_"))}
    env.update(XDG_RUNTIME_DIR=directory, PULSE_SERVER="unix:" + os.path.join(directory, "native"))
    return env


def run(command, env):
    start = time.monotonic()
    done = subprocess.run(command, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=120)
    print(done.stdout, end="")
    return done.returncode, time.monotonic() - start, done.stdout


def record(command, directory):
    """The samples, the time of the first one, and what run() gives"""
    env = environment(directory)
    socket = os.path.join(directory, "native")
    server_env = {k: v for k, v in env.items() if k not in ("DBUS_SESSION_BUS_ADDRESS", "PULSE_SERVER")}
    server_env["PULSE_STATE_PATH"] = directory
    server = subprocess.Popen(
        ["pulseaudio", "-n", "--daemonize=no", "--use-pid-file=no", "--exit-idle-time=-1", "--log-target=file:" + os.path.join(directory, "log"),
         "-L", "module-native-protocol-unix socket=%s auth-anonymous=1" % socket, "-L", "module-null-sink sink_name=test rate=%d" % RATE],
        env=server_env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    recorder = silence = None
    try:
        for _ in range(100):
            if os.path.exists(socket):
                break
            time.sleep(0.1)
        else:
            sys.exit("the audio server does not start")
        recorder = subprocess.Popen(["parec", "-d", "test.monitor", "--format=s16le", "--rate=%d" % RATE, "--channels=1", "--latency-msec=10",
                                     "--raw"], env=env, stdout=subprocess.PIPE)
        # A null sink takes up to two seconds of sound at once unless a stream asks for less, and then nothing. This keeps it at the pace of a
        # device, so that the delays are those of the program.
        silence = subprocess.Popen(["pacat", "--latency-msec=10", "--raw", "/dev/zero"], env=env, stderr=subprocess.DEVNULL)
        data, begins = bytearray(), []

        def read():
            while piece := os.read(recorder.stdout.fileno(), 65536):
                data.extend(piece)
                # A piece can come late and not early, so the earliest one tells when the recording began.
                begins.append(time.time() - len(data) / 2 / RATE)

        reader = threading.Thread(target=read)
        reader.start()
        time.sleep(3) # the sound that the sink took before the silence began
        first = len(begins)
        result = run(command, env)
        time.sleep(1)
        recorder.terminate()
        reader.join()
    finally:
        for process in (recorder, silence, server):
            if process:
                process.terminate()
                process.wait()
    return array.array("h", bytes(data[:len(data) & ~1])), min(begins[first:], default=0), result


def split(samples, rest):
    """The sounds, which have at least so many samples of silence between them, as (start, samples)"""
    sounds, start, last = [], None, None
    for i, value in enumerate(samples):
        if value:
            if start is not None and i - last > rest:
                sounds.append((start, samples[start:last + 1]))
                start = None
            if start is None:
                start = i
            last = i
    if start is not None:
        sounds.append((start, samples[start:last + 1]))
    return sounds


def longest_silence(samples):
    longest = length = 0
    for value in samples:
        length = 0 if value else length + 1
        longest = max(longest, length)
    return longest / RATE


def loudness(samples):
    return math.sqrt(sum(v * v for v in samples) / len(samples))


def check_table(samples):
    """32,768 bytes of 16 at volume 40, of which that at 256 is 32, with the quarter that one oscillator has: a constant with a peak"""
    length, expected = len(samples) / RATE, 32768 / DOC_RATE
    check(abs(length - expected) < 0.005, "table: %.3f s of %.3f s" % (length, expected))
    check(longest_silence(samples) < 0.001, "table: no hole (%.1f ms)" % (longest_silence(samples) * 1000))
    middle = sorted(samples)[len(samples) // 2]
    check(abs(middle - 160) <= 8, "table: level %d of 160" % middle)
    peak = max(range(len(samples)), key=lambda i: samples[i]) / RATE
    check(abs(peak - 256 / DOC_RATE) < 0.001, "table: its peak is %.1f ms after the start, of %.1f ms" % (peak * 1000, 256e3 / DOC_RATE))


def check_note(name, samples):
    """A sine of 440 Hz with the amplitude 100 at volume 127 from two oscillators, for a second between two calls, which come between two pieces of sound. A sample
    too few or too many shows in the length of a wave."""
    length = len(samples) / RATE
    check(0.9 < length < 1.15, "%s: %.3f s" % (name, length))
    rises, low = [], False
    for i, value in enumerate(samples):
        # The steps of the wave can go through zero more than once.
        if value < -1000:
            low = True
        elif value > 1000 and low:
            before = samples[i - 1]
            rises.append(i - (value - 1000) / (value - before))
            low = False
    waves = [b - a for a, b in zip(rises, rises[1:])] or [math.inf]
    pitch = RATE * len(waves) / (rises[-1] - rises[0]) if len(rises) > 1 else 0
    check(abs(pitch - 440) < 1, "%s: %.1f Hz" % (name, pitch))
    # The end is left out, where the note fades.
    worst = max(waves[:-5] or waves, key=lambda w: abs(w - RATE / 440))
    check(abs(worst - RATE / 440) < 3, "%s: every wave is whole; the worst has %.1f samples of %.1f" % (name, worst, RATE / 440))
    middle = loudness(samples[len(samples) // 4:len(samples) // 2])
    check(abs(middle / (12700 / 2 / math.sqrt(2)) - 1) < 0.05, "%s: level %.0f of %.0f" % (name, middle, 12700 / 2 / math.sqrt(2)))


def check_speech(samples, reference):
    """The same as the samples that the program has written, piece by piece"""
    first = next(i for i, v in enumerate(reference) if v)
    last = max(i for i, v in enumerate(reference) if v)
    reference = reference[first:last + 1]
    check(abs(len(samples) / RATE - len(reference) / DOC_RATE) < 0.005, "speech: %.3f s of %.3f s" % (len(samples) / RATE, len(reference) / DOC_RATE))
    again = []
    for i in range(int(len(reference) * RATE / DOC_RATE)):
        place, part = divmod(i * DOC_RATE, RATE)
        after = reference[min(place + 1, len(reference) - 1)]
        again.append(reference[place] + (after - reference[place]) * part / RATE)
    # Each piece of 20 ms is found where it belongs, up to a millisecond away.
    piece, near, worst, where = RATE // 50, RATE // 1000, 1, 0
    for start in range(near, min(len(again), len(samples)) - piece - near, piece):
        want = again[start:start + piece]
        if loudness(want) < 100:
            continue
        best = 0
        for shift in range(-near, near + 1):
            have = samples[start + shift:start + shift + piece]
            both = math.sqrt(sum(v * v for v in want) * sum(v * v for v in have))
            best = max(best, sum(a * b for a, b in zip(want, have)) / both if both else 0)
        if best < worst:
            worst, where = best, start / RATE
    check(worst > 0.9, "speech: every piece is there; the worst, at %.2f s, agrees by %.3f" % (where, worst))
    check(abs(loudness(samples) / loudness(again) - 1) < 0.05, "speech: level %.0f of %.0f" % (loudness(samples), loudness(again)))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--keep", help="write the recording there, 16 bits, mono, %d Hz" % RATE)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    options = parser.parse_args()
    if not all(map(shutil.which, ("pulseaudio", "parec", "pacat"))):
        print("skipped: no pulseaudio, parec and pacat")
        return 77
    with tempfile.TemporaryDirectory() as directory:
        speech = os.path.join(directory, "speech")
        samples, begin, (status, took, output) = record(options.command + [GUEST_ROOT + speech], directory)
        if options.keep:
            with open(options.keep, "wb") as file:
                samples.tofile(file)
        check(status == 0, "with an audio server: exit status %d after %.1f s" % (status, took))
        reference = array.array("h")
        if os.path.exists(speech):
            with open(speech, "rb") as file:
                reference.frombytes(file.read())
        calls = re.findall(r"^(\w+) at ([\d.]+)$", output, re.M)
        sounds = split(samples, RATE // 5)
        check([name for name, _ in calls] == ["table", "note", "note", "note", "speech"] and len(sounds) == len(calls),
              "%d sounds for %d calls" % (len(sounds), len(calls)))
        if len(sounds) == len(calls) == 5 and reference:
            titles = ["table (first sound, the chip not used before)", "note", "note after a rest of 0.5 s", "note after a rest of 3 s", "speech"]
            for title, (start, sound), (name, call) in zip(titles, sounds, calls):
                late = begin + start / RATE - float(call)
                print("        %s: heard %.0f ms after the call" % (title, late * 1000))
                if name == "table":
                    check_table(sound)
                elif name == "note":
                    check_note(title, sound)
                else:
                    check_speech(sound, reference)
    with tempfile.TemporaryDirectory() as directory:
        status, took, _ = run(options.command, environment(directory))
        check(status == 0 and took < 30, "without an audio server: exit status %d after %.1f s" % (status, took))
    print("%d failed" % failures if failures else "all passed")
    return failures != 0


if __name__ == "__main__":
    sys.exit(main())
