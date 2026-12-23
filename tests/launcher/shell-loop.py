#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The launcher's pty forwarding must not lose data. shellLoop() and its signal handler are compiled
from darling.c; this script stands in for the host terminal (pipes), the guest (the pty slave) and
shellspawn (a socket that sends the exit status). Linux only, no Darling needed.

usage: shell-loop.py <path/to/darling.c> [--cc cc]"""
import argparse
import fcntl
import multiprocessing
import os
import pathlib
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import tty

parser = argparse.ArgumentParser()
parser.add_argument("source", type=pathlib.Path, help="darling.c")
parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
args = parser.parse_args()
text = args.source.read_text()


def between(start, end):
    first = text.index(start)
    return text[first:text.index(end, first)]


HEADER = r"""
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>
#include "shellspawn.h"
"""
program = (HEADER
           + between("static void pushShellspawnCommandData(", "static void pushShellspawnCommand(")
           + between("static void restoreTermios(void);\nstatic int _shSockfd", "// Glibc openpty() fails")
           + "int main(int argc, char** argv) { shellLoop(atoi(argv[1]), atoi(argv[2])); return 99; }\n")

STATUS = 7
CASE_SECONDS = 40


def pattern(length):
    return b"".join(b"%07d\n" % i for i in range(length // 8))


class Launcher:
    """shellLoop() on a new pty; self.slave is the guest's end, self.shellspawn the socket."""

    def __init__(self, stdout_blocking=True):
        master, self.slave = os.openpty()
        tty.setraw(self.slave)
        self.shellspawn, self.socket = socket.socketpair()
        self.master = master
        self.stdin_read, self.stdin = os.pipe()
        self.stdout, self.stdout_write = os.pipe()
        fcntl.fcntl(self.stdout_write, fcntl.F_SETPIPE_SZ, 4096)
        os.set_blocking(self.stdout_write, stdout_blocking)
        self.proc = None

    def start(self):
        self.proc = subprocess.Popen([binary, str(self.socket.fileno()), str(self.master)], stdin=self.stdin_read,
                                     stdout=self.stdout_write, pass_fds=(self.socket.fileno(), self.master))
        os.close(self.stdout_write)
        return self

    def exit_guest(self):
        self.shellspawn.sendall(struct.pack("i", STATUS))

    def output(self, before_each_read=lambda: None, seconds=30):
        """Everything the launcher writes until it ends."""
        got = bytearray()
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            before_each_read()
            if select.select([self.stdout], [], [], 0.1)[0]:
                chunk = os.read(self.stdout, 4096)
                if not chunk:
                    return bytes(got)
                got += chunk
        raise AssertionError(f"the launcher did not end; {len(got)} bytes of output")

    def guest_reads(self, length):
        got = bytearray()
        while len(got) < length and select.select([self.slave], [], [], 3)[0]:
            got += os.read(self.slave, 4096)
        return bytes(got)

    def close(self):
        if self.proc is not None and self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()
        for fd in (self.master, self.stdin_read, self.stdin, self.stdout, self.slave):
            os.close(fd)
        self.shellspawn.close()
        self.socket.close()


def write_all(fd, data):
    view = memoryview(data)
    while view:
        view = view[os.write(fd, view):]


def background(function):
    thread = threading.Thread(target=function, daemon=True)
    thread.start()
    return thread


def same(got, sent, what):
    assert got == sent, f"{what}: {len(got)} of {len(sent)} bytes arrived" + ("" if len(got) != len(sent) else ", changed")


def ended(launcher):
    assert launcher.proc.wait(5) == STATUS, f"exit status {launcher.proc.returncode}, expected {STATUS}"


def nonblocking_stdout(launcher):
    data = pattern(200000)
    launcher.start()

    def guest():
        write_all(launcher.slave, data)
        launcher.exit_guest()
    background(guest)
    time.sleep(0.5)  # let stdout fill up
    same(launcher.output(), data, "output to a non-blocking stdout")
    ended(launcher)


def interrupted_write(launcher):
    data = pattern(200000)
    launcher.start()

    def guest():
        write_all(launcher.slave, data)
        launcher.exit_guest()
    background(guest)

    def resize():  # while the launcher waits for room in stdout
        time.sleep(0.002)
        if launcher.proc.poll() is None:
            launcher.proc.send_signal(signal.SIGWINCH)
        time.sleep(0.001)
    time.sleep(0.2)
    same(launcher.output(resize), data, "output across window size changes")
    ended(launcher)


def busy_guest_input(launcher):
    data = pattern(200000)
    launcher.start()
    background(lambda: write_all(launcher.stdin, data))
    time.sleep(0.5)  # the guest reads nothing while the pty fills up
    same(launcher.guest_reads(len(data)), data, "input to a busy guest")
    launcher.exit_guest()
    launcher.output()
    ended(launcher)


def guest_blocked_on_output(launcher):
    typed, printed = pattern(100000), pattern(200000)
    launcher.start()
    received = []
    background(lambda: write_all(launcher.stdin, typed))

    def guest():  # reads its input only after all of its output is taken
        time.sleep(0.5)
        write_all(launcher.slave, printed)
        received.append(launcher.guest_reads(len(typed)))
        launcher.exit_guest()
    background(guest)
    same(launcher.output(), printed, "output while input waits")
    same(received[0], typed, "input to a guest blocked on output")
    ended(launcher)


def fill_pty(launcher):
    """As much as the pty takes while nobody reads it, which differs between kernels."""
    data = pattern(1 << 20)
    queued = 0
    os.set_blocking(launcher.slave, False)
    try:
        while queued < len(data):
            queued += os.write(launcher.slave, data[queued:queued + 4096])
    except BlockingIOError:
        pass
    assert queued > 8192, f"the pty took only {queued} bytes"
    return data[:queued]


def queued_output_at_exit(launcher):
    data = fill_pty(launcher)
    launcher.exit_guest()  # both are there when the launcher first looks; the slave stays open
    launcher.start()
    same(launcher.output(), data, "output queued at exit")
    ended(launcher)


def signals_after_exit(launcher):
    data = fill_pty(launcher)
    launcher.exit_guest()
    launcher.shellspawn.close()  # as shellspawn does right after it sent the status
    launcher.start()
    time.sleep(0.5)  # let stdout fill up

    def forwarded_signal():
        if launcher.proc.poll() is None:
            launcher.proc.send_signal(signal.SIGCONT)
        time.sleep(0.01)
    same(launcher.output(forwarded_signal), data, "output with signals after the guest's exit")
    ended(launcher)


def writer_left_behind(launcher):
    # keeps the pty open and writes on after the guest's exit
    writer = subprocess.Popen(["yes"], stdin=subprocess.DEVNULL, stdout=launcher.slave)
    try:
        time.sleep(0.2)
        launcher.exit_guest()
        launcher.start()
        launcher.output(seconds=20)
        ended(launcher)
    finally:
        writer.kill()
        writer.wait()


def run(case):
    os.setpgid(0, 0)  # the launcher and the guest's processes go with the case
    launcher = Launcher(stdout_blocking=case is not nonblocking_stdout)
    try:
        case(launcher)
        print(f"PASS {case.__name__}", flush=True)
    except Exception as error:
        print(f"FAIL {case.__name__}: {error}", flush=True)
        sys.exit(1)
    finally:
        launcher.close()


failed = 0
with tempfile.TemporaryDirectory() as work:
    source = pathlib.Path(work, "shell-loop.c")
    source.write_text(program)
    binary = str(pathlib.Path(work, "shell-loop"))
    subprocess.run([args.cc, "-std=gnu11", "-O2", "-D_GNU_SOURCE", f"-I{args.source.resolve().parent.parent / 'shellspawn'}",
                    str(source), "-o", binary], check=True)
    # each case in its own process, so that one that hangs cannot hide the others
    context = multiprocessing.get_context("fork")
    for case in (nonblocking_stdout, interrupted_write, busy_guest_input, guest_blocked_on_output,
                 queued_output_at_exit, signals_after_exit, writer_left_behind):
        print(f"RUN {case.__name__}", flush=True)
        process = context.Process(target=run, args=(case,))
        process.start()
        process.join(CASE_SECONDS)
        if process.is_alive():
            print(f"FAIL {case.__name__}: still running after {CASE_SECONDS} s", flush=True)
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        process.join(5)
        failed += process.exitcode != 0
raise SystemExit(1 if failed else 0)
