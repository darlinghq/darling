#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Emit a flat x86_64 test guest image, hand-assembled from the public Intel opcode encodings (no assembler,
no Apple tool or binary).

Usage: mkguest.py OUT [--mode MODE] (run with python3 -I)

Image format: raw bytes loaded by fex_host at guest address 0x10000; execution starts at its first byte;
the message string is at image offset 0x100 (guest 0x10100).

Syscall convention (defined by fex_host, the Darwin x86_64 one that Darling's x86_64 Mach-O guests use):
rax = 0x2000000 | BSD number, args rdi, rsi, rdx, r10, r8, r9, `syscall`. On error the kernel sets CF and
returns the errno in rax; on success CF is clear. Numbers fex_host knows: exit 1, write 4, mprotect 74.

Modes: hello (write "hello x86_64\\n" to fd 1, exit(0)), hello_mut (same code, string "hullo x86_64\\n"),
exit3 (exit(3)), badfd (write to fd 99, exit with the errno: 9), mprotect4k (mprotect of a 4 KiB subrange of a
16 KiB host page, exits with the errno), badsys (unknown syscall number 0x2000fff), linuxsys (Linux write
number 1, unsupported by this convention), ud2 (UD2), badop (0x06, invalid in 64-bit mode), fault_far (load
from guest 0x700000000000, outside the guest window), fault_hole (load from guest 0x300000, inside the
window but not mapped), write_far (write(1) from guest 0x700000000000, host refuses: exit 70), write_huge (write(1) with
length 0xfffffffffffff000: exit 70), write_hole (write(1) from the unmapped in-window guest 0x300000: EFAULT, exit 14),
loop (jmp $, a runaway guest), write_fd3 (write to fd 3, which fex_host refuses: EBADF, exit 9),
exit256 and exit70 (exit statuses fex_host rejects: out of range, and reserved for harness failures).
"""
import struct
import sys

SYS_EXIT, SYS_WRITE, SYS_MPROTECT = 0x2000001, 0x2000004, 0x200004A
STR_OFF = 0x100
IMG_SIZE = 0x200


def mov_eax(v): return b"\xB8" + struct.pack("<I", v)      # mov eax, imm32
def mov_edi(v): return b"\xBF" + struct.pack("<I", v)      # mov edi, imm32
def mov_esi(v): return b"\xBE" + struct.pack("<I", v)      # mov esi, imm32
def mov_edx(v): return b"\xBA" + struct.pack("<I", v)      # mov edx, imm32


SYSCALL = b"\x0F\x05"
XOR_EDX = b"\x31\xD2"
# exit(errno-or-0): CF set -> edi = eax (errno), else edi = 0; then exit.
EXIT_WITH_ERRNO = (b"\x73\x04"          # jnc +4
                   b"\x89\xC7"          # mov edi, eax
                   b"\xEB\x02"          # jmp +2
                   b"\x31\xFF"          # xor edi, edi
                   + mov_eax(SYS_EXIT) + SYSCALL)


def write_call(fd, msg_len):
    return mov_eax(SYS_WRITE) + mov_edi(fd) + mov_esi(0x10000 + STR_OFF) + mov_edx(msg_len) + SYSCALL


def build(mode):
    msg = b"hello x86_64\n"
    if mode == "hello_mut":
        msg = b"hullo x86_64\n"
    if mode in ("hello", "hello_mut"):
        code = write_call(1, len(msg)) + EXIT_WITH_ERRNO
    elif mode == "exit3":
        code = mov_eax(SYS_EXIT) + mov_edi(3) + SYSCALL
    elif mode == "badfd":
        code = write_call(99, len(msg)) + EXIT_WITH_ERRNO
    elif mode == "mprotect4k":
        # mprotect(0x11000, 0x1000, PROT_NONE): 4 KiB aligned, not 16 KiB aligned
        code = mov_eax(SYS_MPROTECT) + mov_edi(0x11000) + mov_esi(0x1000) + XOR_EDX + SYSCALL + EXIT_WITH_ERRNO
    elif mode == "badsys":
        code = mov_eax(0x2000FFF) + SYSCALL + EXIT_WITH_ERRNO
    elif mode == "linuxsys":
        code = mov_eax(1) + mov_edi(1) + mov_esi(0x10000 + STR_OFF) + mov_edx(len(msg)) + SYSCALL + EXIT_WITH_ERRNO
    elif mode == "write_far":
        code = (mov_eax(SYS_WRITE) + mov_edi(1) + b"\x48\xBE" + struct.pack("<Q", 0x700000000000)
                + mov_edx(len(msg)) + SYSCALL + EXIT_WITH_ERRNO)
    elif mode == "write_huge":
        code = (mov_eax(SYS_WRITE) + mov_edi(1) + mov_esi(0x10000 + STR_OFF) + b"\x48\xBA"
                + struct.pack("<Q", 0xFFFFFFFFFFFFF000) + SYSCALL + EXIT_WITH_ERRNO)
    elif mode == "write_hole":
        code = mov_eax(SYS_WRITE) + mov_edi(1) + mov_esi(0x300000) + mov_edx(len(msg)) + SYSCALL + EXIT_WITH_ERRNO
    elif mode == "write_fd3":
        code = write_call(3, len(msg)) + EXIT_WITH_ERRNO
    elif mode == "exit256":
        code = mov_eax(SYS_EXIT) + mov_edi(256) + SYSCALL
    elif mode == "exit70":
        code = mov_eax(SYS_EXIT) + mov_edi(70) + SYSCALL
    elif mode == "loop":
        code = b"\xEB\xFE"
    elif mode == "ud2":
        code = b"\x0F\x0B"
    elif mode == "badop":
        code = b"\x06"
    elif mode == "fault_far":
        code = b"\x48\xB8" + struct.pack("<Q", 0x700000000000) + b"\x48\x8B\x18"   # mov rax, imm64; mov rbx,[rax]
    elif mode == "fault_hole":
        code = mov_eax(0x300000) + b"\x8B\x18"                                      # mov eax, imm32; mov ebx,[rax]
    else:
        sys.exit("unknown mode " + mode)
    assert len(code) < STR_OFF
    return code.ljust(STR_OFF, b"\xCC") + msg.ljust(IMG_SIZE - STR_OFF, b"\x00")


def main():
    args = sys.argv[1:]
    mode = "hello"
    if "--mode" in args:
        i = args.index("--mode")
        mode = args[i + 1]
        del args[i:i + 2]
    if len(args) != 1:
        sys.exit("usage: mkguest.py OUT [--mode MODE]")
    with open(args[0], "wb") as f:
        f.write(build(mode))


main()
