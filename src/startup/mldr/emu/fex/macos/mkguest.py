#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Emit a flat x86_64 test guest image, hand-assembled from the public Intel opcode encodings (no assembler,
no Apple tool or binary).

Usage: mkguest.py OUT [--mode MODE] [--format flat|i386|x86_64|fat] (run with python3 -I)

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

Formats i386 and x86_64 emit a thin Mach-O (cputype 7 / 0x01000007, MH_EXECUTE, LC_UNIXTHREAD) that the mapper
(src/startup/mldr/macos/macho_map.c) loads; fat emits a universal file with the i386 and x86_64 "hello" slices.
i386 syscall convention (the Darwin one, fex_host side): `int 0x80`, eax = BSD number, arguments on the stack
starting at esp+4 (esp+0 is the return-address slot of libsyscall's stub), a 64-bit argument takes two
dwords, low first; success returns eax (and edx for a 64-bit result), error sets CF and returns the errno in
eax. Numbers fex_host knows: exit 1, write 4, lseek 199. The image has text at 0x1000 (code at +0x200, message
at +0x400) and a 4 KiB data segment at 0x2000 (0x100 file bytes, rest bss). i386 modes: hello, hello_mut, exit3,
dec32 (a 0x48 byte is `dec eax`, not REX), badfd and lseek_badfd (fd 99: EBADF, exit 9), write_fd3 and lseek_fd3 (fd 3, which fex_host refuses even when open), data (store and load in the data segment), lseek (64-bit
argument pair and result), badsys, sysenter (0F 34, translated in i386 via ecx/edx and #UD in x86_64), ud2, loop, fault_hole,
fault_peel, fault_below, fault_wrap_big and fault_wrap_sib (loads past either end of the window), push_wrap (esp 0 then push), write_far,
write_huge, write_hole, write_hole4k (wild buffers), stack_wild and stack_hole (wild esp at the syscall), exit256, exit70.
x86_64 Mach-O modes: hello.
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
    elif mode == "escape_host_read":
        code = b"\x48\xB8" + struct.pack("<Q", 0xFFFFFFFFFFE00000) + b"\x48\x8B\x18"
    elif mode == "escape_host_write":
        code = (b"\x48\xB8" + struct.pack("<Q", 0xFFFFFFFFFFE00000)
                + b"\xC7\x00" + struct.pack("<I", 0xDEADBEEF) + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "escape_boundary":
        code = b"\x48\xB8" + struct.pack("<Q", 0x1000000000) + b"\x48\x8B\x18"
    elif mode == "escape_neg_disp":
        code = (mov_eax(0xDEADBEEF) + b"\x66\x0F\x6E\xC0" + b"\x48\xBB" + struct.pack("<Q", 0x10000)
                + b"\xF3\x0F\x7F\x83" + struct.pack("<i", -0x210000) + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "escape_sib_index":
        code = (mov_eax(0xDEADBEEF) + b"\x66\x0F\x6E\xC0" + b"\x48\xBB" + struct.pack("<Q", 0x10000)
                + b"\x48\xB9" + struct.pack("<Q", 0xFFFFFFFFFFDF0000)
                + b"\xF3\x0F\x7F\x04\x0B" + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "escape_push":
        code = (b"\x48\xBC" + struct.pack("<Q", 0xFFFFFFFFFFE00008) + mov_eax(0xDEADBEEF)
                + b"\x50" + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "escape_rep_stos":
        code = (b"\x48\xBF" + struct.pack("<Q", 0xFFFFFFFFFFE00000) + b"\xB9" + struct.pack("<I", 1)
                + mov_eax(0xDEADBEEF) + b"\xF3\x48\xAB" + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "escape_cmpxchg16b":
        code = (b"\x48\xBF" + struct.pack("<Q", 0xFFFFFFFFFFE00000) + b"\x31\xC0\x31\xD2\x31\xDB\x31\xC9"
                + b"\xF0\x48\x0F\xC7\x0F" + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "escape_rep_stos_overrun":
        code = (b"\x48\xBF" + struct.pack("<Q", 0x0FFFFFFFF0) + b"\xB9" + struct.pack("<I", 0x1000)
                + mov_eax(0xAA) + b"\xF3\xAA" + mov_eax(SYS_EXIT) + b"\x31\xFF" + SYSCALL)
    elif mode == "sysenter_ud":
        code = b"\x0F\x34"
    elif mode == "fault_hole":
        code = mov_eax(0x300000) + b"\x8B\x18"                                      # mov eax, imm32; mov ebx,[rax]
    else:
        sys.exit("unknown mode " + mode)
    assert len(code) < STR_OFF
    return code.ljust(STR_OFF, b"\xCC") + msg.ljust(IMG_SIZE - STR_OFF, b"\x00")


# ---- i386 and x86_64 Mach-O images ----
I386_BASE, X64_BASE = 0x1000, 0x100000000
CODE_OFF, MSG_OFF = 0x200, 0x400
DATA_FILE_OFF, DATA_FILE_SIZE = 0x1000, 0x100
BSD_EXIT, BSD_WRITE, BSD_LSEEK = 1, 4, 199
STACK_TOP32 = 0xB0100000  # top of the stack fex_host maps for an i386 guest


def push32(v): return b"\x68" + struct.pack("<I", v & 0xFFFFFFFF)
def push8(v): return b"\x6A" + struct.pack("<b", v)
PUSH_EAX = b"\x50"
INT80 = b"\xCD\x80"


def asm(items):
    """Concatenate bytes; ('j', opcode, label) is a short jump to ('l', label). Resolved in two passes."""
    pos, o = {}, 0
    for it in items:
        if isinstance(it, bytes):
            o += len(it)
        elif it[0] == "j":
            o += 2
        else:
            pos[it[1]] = o
    out, o = b"", 0
    for it in items:
        if isinstance(it, bytes):
            out += it
        elif it[0] == "j":
            rel = pos[it[2]] - (o + 2)
            assert -128 <= rel < 128, "short jump out of range"
            out += bytes([it[1]]) + struct.pack("<b", rel)
        o = len(out)
    return out


def i386_exit_with_errno():
    # after a syscall: CF set -> exit(errno in eax), else exit(0). Arguments sit above a dummy return slot.
    return asm([("j", 0x73, "ok"), PUSH_EAX, PUSH_EAX, ("j", 0xEB, "go"), ("l", "ok"), push8(0), PUSH_EAX,
                ("l", "go"), mov_eax(BSD_EXIT), INT80])


def i386_exit(status): return push32(status) + PUSH_EAX + mov_eax(BSD_EXIT) + INT80
def i386_write(fd, buf, n): return push32(n) + push32(buf) + push32(fd) + PUSH_EAX + mov_eax(BSD_WRITE) + INT80


def i386_lseek(lo, hi, whence, fd=1):
    return push32(whence) + push32(hi) + push32(lo) + push8(fd) + PUSH_EAX + mov_eax(BSD_LSEEK) + INT80


def i386_lseek_code(msg_addr, msg_len):
    # write hello; lseek(1, 0x100000003, SEEK_SET) must return edx:eax = 1:3, lseek(1, -2, SEEK_CUR) then 1:1.
    # Failures exit 41 (first result), 42 (second), 43 (CF set).
    add20, cmp_eax, cmp_edx = b"\x83\xC4\x14", lambda v: b"\x83\xF8" + bytes([v]), lambda v: b"\x83\xFA" + bytes([v])
    return asm([i386_write(1, msg_addr, msg_len), b"\x83\xC4\x10",
                i386_lseek(3, 1, 0), ("j", 0x72, "f43"), add20, cmp_eax(3), ("j", 0x75, "f41"), cmp_edx(1), ("j", 0x75, "f41"),
                i386_lseek(0xFFFFFFFE, 0xFFFFFFFF, 1), ("j", 0x72, "f43"), add20, cmp_eax(1), ("j", 0x75, "f42"), cmp_edx(1),
                ("j", 0x75, "f42"), i386_exit(0),
                ("l", "f41"), i386_exit(41), ("l", "f42"), i386_exit(42), ("l", "f43"), i386_exit(43)])


SYSENTER_INLINE = b"\xE8\x02\x00\x00\x00\xEB\x07\x5A\x89\xE1\x0F\x34\x0F\x0B"
# Poisons esp to unmapped 0x300000 after saving it in ecx: proves HandleSyscall32 reads args from ecx and restores esp.
SYSENTER_ESP_CLOBBER = b"\xE8\x02\x00\x00\x00\xEB\x0C\x5A\x89\xE1\xBC\x00\x00\x30\x00\x0F\x34\x0F\x0B"
# Sets ecx to unmapped 0x300000 while keeping valid edx return address: proves EFAULT returns cleanly to edx.
SYSENTER_HOLE = b"\xE8\x02\x00\x00\x00\xEB\x0A\x5A\xB9\x00\x00\x30\x00\x0F\x34\x0F\x0B"


def i386_sysenter_write(fd, buf, n, trap=SYSENTER_INLINE):
    return push32(n) + push32(buf) + push32(fd) + PUSH_EAX + mov_eax(BSD_WRITE) + trap


def i386_sysenter_exit(status, trap=SYSENTER_INLINE):
    return push32(status) + PUSH_EAX + mov_eax(BSD_EXIT) + trap


def i386_sysenter_lseek(lo, hi, whence, fd=1):
    return push32(whence) + push32(hi) + push32(lo) + push8(fd) + PUSH_EAX + mov_eax(BSD_LSEEK) + SYSENTER_INLINE


def i386_sysenter_lseek_code(msg_addr, msg_len):
    add20, cmp_eax, cmp_edx = b"\x83\xC4\x14", lambda v: b"\x83\xF8" + bytes([v]), lambda v: b"\x83\xFA" + bytes([v])
    return asm([i386_sysenter_write(1, msg_addr, msg_len), b"\x83\xC4\x10",
                i386_sysenter_lseek(3, 1, 0), ("j", 0x72, "f43"), add20, cmp_eax(3), ("j", 0x75, "f41"), cmp_edx(1), ("j", 0x75, "f41"),
                i386_sysenter_lseek(0xFFFFFFFE, 0xFFFFFFFF, 1), ("j", 0x72, "f43"), add20, cmp_eax(1), ("j", 0x75, "f42"), cmp_edx(1),
                ("j", 0x75, "f42"), i386_sysenter_exit(0),
                ("l", "f41"), i386_exit(41), ("l", "f42"), i386_exit(42), ("l", "f43"), i386_exit(43)])


def i386_code(mode, msg):
    msg_addr, n = I386_BASE + MSG_OFF, len(msg)
    mov_esp = lambda v: b"\xBC" + struct.pack("<I", v)
    if mode in ("hello", "hello_mut"):
        return i386_write(1, msg_addr, n) + i386_exit_with_errno()
    if mode == "exit3": return i386_exit(3)
    if mode == "exit256": return i386_exit(256)
    if mode == "exit70": return i386_exit(70)
    if mode == "dec32":  # 0x48 is `dec eax` here: exit(0x10 - 1)
        return mov_eax(0x10) + b"\x48" + PUSH_EAX + PUSH_EAX + mov_eax(BSD_EXIT) + INT80
    if mode == "data":  # store to and load from the data segment, exit with the value
        return (b"\xC7\x05" + struct.pack("<II", 0x2000, 0x41) + b"\xA1" + struct.pack("<I", 0x2000)
                + PUSH_EAX + PUSH_EAX + mov_eax(BSD_EXIT) + INT80)
    if mode == "lseek": return i386_lseek_code(msg_addr, n)
    if mode == "badfd": return i386_write(99, msg_addr, n) + i386_exit_with_errno()
    if mode == "lseek_badfd": return i386_lseek(0, 0, 0, 99) + i386_exit_with_errno()
    if mode == "badsys": return mov_eax(0xFFF) + INT80 + i386_exit_with_errno()
    if mode == "sysenter":
        return i386_sysenter_write(1, msg_addr, n) + b"\x83\xC4\x10" + i386_sysenter_exit(0)
    if mode == "sysenter_esp_clobber":
        return (i386_sysenter_write(1, msg_addr, n, SYSENTER_ESP_CLOBBER) + b"\x83\xC4\x10"
                + i386_sysenter_exit(0, SYSENTER_ESP_CLOBBER))
    if mode == "sysenter_err":
        return i386_sysenter_write(99, msg_addr, n) + i386_exit_with_errno()
    if mode == "sysenter_lseek":
        return i386_sysenter_lseek_code(msg_addr, n)
    if mode == "sysenter_stack_hole":
        # Verify CF=1 (44 if clear) and esp==ecx (45 if mismatch) before restoring a valid stack and exiting EFAULT (14).
        return asm([mov_eax(BSD_WRITE), SYSENTER_HOLE,
                    ("j", 0x72, "cf_ok"), mov_eax(44), ("j", 0xEB, "done"),
                    ("l", "cf_ok"), b"\x39\xCC", ("j", 0x74, "done"), mov_eax(45),
                    ("l", "done"), mov_esp(STACK_TOP32 - 0x1000), PUSH_EAX, PUSH_EAX, mov_eax(BSD_EXIT), INT80])
    if mode == "sysenter_stack_wild":
        return b"\xB9" + struct.pack("<I", 0xFFFFFFFC) + mov_eax(BSD_WRITE) + b"\x0F\x34"
    if mode == "ud2": return b"\x0F\x0B"
    if mode == "loop": return b"\xEB\xFE"
    if mode == "fault_hole": return mov_eax(0x300000) + b"\x8B\x18"
    # Loads past the window ends: a displacement under 16 KiB is added without wrapping (fault in the guard space),
    # larger ones and index registers wrap in 32 bits (see PROVENANCE.md).
    if mode == "fault_peel": return mov_eax(0xFFFFFFFF) + b"\x8B\x58\x10"              # mov ebx,[eax+0x10]
    if mode == "fault_below": return mov_eax(0) + b"\x8B\x58\xF0"                      # mov ebx,[eax-0x10]
    if mode == "fault_wrap_big": return mov_eax(0xFFFFFFFF) + b"\x8B\x98" + struct.pack("<I", 0x8000)   # [eax+0x8000] = 0x7fff
    if mode == "fault_wrap_sib":  # mov ebx,[eax+ecx*4+0x300005], eax = ecx = -1: wraps to 0x300000
        return mov_eax(0xFFFFFFFF) + b"\xB9" + struct.pack("<I", 0xFFFFFFFF) + b"\x8B\x9C\x88" + struct.pack("<I", 0x300005)
    if mode == "push_wrap": return b"\x31\xE4" + PUSH_EAX                                 # xor esp,esp; push eax: faults below the window
    if mode == "write_far": return i386_write(1, 0xFFFFFF00, 0x200) + i386_exit_with_errno()
    if mode == "write_huge": return i386_write(1, msg_addr, 0xFFFFF000) + i386_exit_with_errno()
    if mode == "write_hole": return i386_write(1, 0x300000, n) + i386_exit_with_errno()
    if mode == "write_hole4k": return i386_write(1, 0x3000, n) + i386_exit_with_errno()   # unmapped 4K page in a populated host page
    if mode == "write_fd3": return i386_write(3, msg_addr, n) + i386_exit_with_errno()
    if mode == "lseek_fd3": return i386_lseek(0, 0, 2, 3) + i386_exit_with_errno()
    if mode == "stack_wild":  # the arguments start at 4 GiB: outside the window
        return mov_esp(0xFFFFFFFC) + mov_eax(BSD_WRITE) + INT80
    if mode == "stack_hole":  # arguments in an unmapped page: EFAULT, then a sane stack to exit with the errno
        return (mov_esp(0x300000) + mov_eax(BSD_WRITE) + INT80 + mov_esp(STACK_TOP32 - 0x1000) + PUSH_EAX + PUSH_EAX
                + mov_eax(BSD_EXIT) + INT80)
    sys.exit("unknown i386 mode " + mode)


def x64_hello_code(msg):
    # lea rsi,[rip+msg] sits after two 5-byte movs and is 7 bytes long; the message is at X64_BASE + MSG_OFF
    lea = b"\x48\x8D\x35" + struct.pack("<i", MSG_OFF - (CODE_OFF + 10 + 7))
    return mov_eax(SYS_WRITE) + mov_edi(1) + lea + mov_edx(len(msg)) + SYSCALL + EXIT_WITH_ERRNO


def lc_seg(fmt, name, vmaddr, vmsize, fileoff, filesize, maxprot, initprot):
    n = name.encode().ljust(16, b"\0")
    if fmt == "i386":
        return struct.pack("<II16s8I", 1, 56, n, vmaddr, vmsize, fileoff, filesize, maxprot, initprot, 0, 0)
    return struct.pack("<II16s4Q4I", 0x19, 72, n, vmaddr, vmsize, fileoff, filesize, maxprot, initprot, 0, 0)


def build_macho(fmt, mode):
    """A thin MH_EXECUTE: __PAGEZERO, __TEXT (file 0..0x1000, r-x), __DATA (0x100 file bytes, 0x1000 bytes in
    memory, rw-), LC_UNIXTHREAD. The unix-thread state is all zero but the program counter."""
    if fmt == "fat":
        i, x = build_macho("i386", "hello"), build_macho("x86_64", "hello")
        return fat([(7, 3, i), (0x01000007, 3, x)])
    msg = b"hello i386\n" if fmt == "i386" else b"hello x86_64\n"
    if mode == "hello_mut":
        msg = msg.replace(b"hello", b"hullo")
    if fmt == "i386":
        code, base, pz = i386_code(mode, msg), I386_BASE, (0, 0x1000)
        thread = struct.pack("<IIII16I", 5, 80, 1, 16, *([0] * 10 + [base + CODE_OFF] + [0] * 5))
        hdr = lambda ncmds, size: struct.pack("<7I", 0xFEEDFACE, 7, 3, 2, ncmds, size, 1)
    elif fmt == "x86_64":
        if mode not in ("hello", "hello_mut"):
            sys.exit("unknown x86_64 Mach-O mode " + mode)
        code, base, pz = x64_hello_code(msg), X64_BASE, (0, X64_BASE)
        thread = struct.pack("<IIII21Q", 5, 184, 4, 42, *([0] * 16 + [base + CODE_OFF] + [0] * 4))
        hdr = lambda ncmds, size: struct.pack("<8I", 0xFEEDFACF, 0x01000007, 3, 2, ncmds, size, 1, 0)
    else:
        sys.exit("unknown format " + fmt)
    cmds = (lc_seg(fmt, "__PAGEZERO", pz[0], pz[1], 0, 0, 0, 0)
            + lc_seg(fmt, "__TEXT", base, 0x1000, 0, 0x1000, 7, 5)
            + lc_seg(fmt, "__DATA", base + 0x1000, 0x1000, DATA_FILE_OFF, DATA_FILE_SIZE, 7, 3) + thread)
    text = hdr(4, len(cmds)) + cmds
    assert len(text) <= CODE_OFF and len(code) < MSG_OFF - CODE_OFF
    text = text.ljust(CODE_OFF, b"\0") + code.ljust(MSG_OFF - CODE_OFF, b"\xCC") + msg.ljust(0x1000 - MSG_OFF, b"\0")
    return text + b"\0" * DATA_FILE_SIZE


def fat(slices):
    """A universal file (32-bit rows, big-endian); the first slice starts at 16 KiB and each next one on the
    following 16 KiB boundary."""
    rows, body, off = b"", b"", 0x4000
    for cpu, sub, data in slices:
        rows += struct.pack(">5I", cpu, sub, off, len(data), 14)
        padded = data.ljust((len(data) + 0x3FFF) & ~0x3FFF, b"\0")
        body, off = body + padded, off + len(padded)
    return (struct.pack(">II", 0xCAFEBABE, len(slices)) + rows).ljust(0x4000, b"\0") + body


def main():
    args = sys.argv[1:]
    mode = "hello"
    fmt = "flat"
    if "--mode" in args:
        i = args.index("--mode")
        mode = args[i + 1]
        del args[i:i + 2]
    if "--format" in args:
        i = args.index("--format")
        fmt = args[i + 1]
        del args[i:i + 2]
    if len(args) != 1:
        sys.exit("usage: mkguest.py OUT [--mode MODE] [--format flat|i386|x86_64|fat]")
    with open(args[0], "wb") as f:
        f.write(build(mode) if fmt == "flat" else build_macho(fmt, mode))


main()
