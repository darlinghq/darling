#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for the i386 and Mach-O parts of fex_host.cpp: every mutant must fail src/startup/mldr-macos/emu/fex/run.sh at a test, not at
the compiler. Accepted survivor, not probed: IS64BIT_MODE=0 (as Darling's adapter sets it) versus 1 with CS.L=0 changes nothing these guests can see.
Needs the FEXCore build of a normal run.sh run (OUT). Run with python3 -I; about 15 s per mutant.
Exit 1 if the baseline fails or any mutant survives."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = open(os.path.join(HERE, "fex_host.cpp")).read()
I32_WRITE_FD = "      if (a[0] != 1 && a[0] != 2) {\n        err = EBADF;\n        break;\n      }\n"

# (name, old, new); old must occur exactly once
M = [
 ("lseek ignores the high word", "(static_cast<uint64_t>(a[2]) << 32) | a[1]", "a[1]"),
 ("lseek returns no edx", "if (nr == kBsdLseek) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);", ""),
 ("arguments read from esp, not esp+4", "esp + 4 + 4 * i", "esp + 4 * i"),
 ("error does not set CF", "      fl |= 1u;\n      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(err);", "      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(err);"),
 ("64-bit code segment for i386", "cs->L = g_is32 ? 0 : 1;", "cs->L = 1;"),
 ("i386 window is 64 GiB", "const uint64_t size = g_is32 ? kWindow32 : kWindowSize;", "const uint64_t size = kWindowSize;"),
 ("stack read without gmem_check", "if (gmem_check(reinterpret_cast<uint64_t>(p), 4, GMEM_PROT_READ) != 0) return false;", ""),
 ("write without gmem_check", "if (a[2] && gmem_check(reinterpret_cast<uint64_t>(p), a[2], GMEM_PROT_READ) != 0) {", "if (0) {"),
 ("i386 exit status unchecked", 'if (a[0] > 255 || a[0] == 70) die("guest exit status %u is out of range or reserved", a[0]);', ""),
 ("i386 exit 70 accepted", " || a[0] == 70", ""),
 ("i386 write serves every fd", I32_WRITE_FD + "      void* p", "      void* p"),
 ("i386 lseek serves every fd", I32_WRITE_FD + "      off_t r", "      off_t r"),
 ("int 0x80 steps 3 bytes", "s.rip += 2; // step over the 2-byte `int 0x80`", "s.rip += 3;"),
 ("Mach-O 0xfeedface not recognised", "m == 0xfeedface ||", ""),
 ("default mode is i386", 'const char* mode = "x86_64";', 'const char* mode = "i386";'),
 ("unsupported i386 syscall ignored", 'default: die("unsupported guest syscall 0x%x at eip 0x%llx", nr, (unsigned long long)s.rip);', "default: break;"),
]

def run(src, out):
    d = os.path.join(out, "src"); os.makedirs(d)
    open(os.path.join(d, "fex_host.cpp"), "w").write(src)
    env = dict(os.environ, FEX_HOST_SRC=os.path.join(d, "fex_host.cpp"), HOST_OUT=os.path.join(out, "host"))
    try:
        p = subprocess.run([os.path.join(HERE, "run.sh")], env=env, capture_output=True, text=True, timeout=600)
    except subprocess.TimeoutExpired:
        return "timeout", ""
    return p.returncode, "\n".join((p.stdout + p.stderr).strip().splitlines()[-3:])

def main():
    tmp = tempfile.mkdtemp(prefix="fex_probes_")
    survivors = []
    try:
        rc, tail = run(SRC, os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED", tail); return 1
        for i, (name, old, new) in enumerate(M):
            n = SRC.count(old)
            if n != 1:
                print("BAD PROBE %-40s pattern occurs %d times" % (name, n)); return 2
            rc, tail = run(SRC.replace(old, new), os.path.join(tmp, "m%d" % i))
            if "error generated" in tail or "errors generated" in tail or ": error:" in tail:
                print("BAD PROBE %-40s does not compile: %s" % (name, tail)); return 2
            killed = rc != 0
            print("%-8s %-40s %s" % ("killed" if killed else "SURVIVED", name, tail.splitlines()[-2] if killed and len(tail.splitlines()) > 1 else ""), flush=True)
            if not killed: survivors.append(name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("%d mutants, %d killed, %d survived" % (len(M), len(M) - len(survivors), len(survivors)))
    return 1 if survivors else 0

sys.exit(main())
