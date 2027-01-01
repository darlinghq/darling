#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for tests/mldr/macos/mt_run.sh: each mutant must fail its listed cases in 5 runs of 5 and no other case.
Run with python3 -I, env as for mt_run.sh (OUT is taken for the mutants' builds). Exit 1 on any surviving mutant."""
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
FEX = os.path.join(REPO, "src/startup/mldr/emu/fex/macos")
RUN = os.path.join(HERE, "mt_run.sh")
RUNS = 5
MLDR = os.path.join(REPO, "src/startup/mldr/macos")
TEST, HOST, EMU, GMEM, GSYS = "fex_mt_test.cpp", "fex_host.cpp", "fex_mem_emu.h", "gmem.c", "guest_sys.c"

# (name, file, old, new, cases that must fail[, cases that may: the outcome depends on which thread compiled the block])
M = [
    ("no InvalidateThreadCachedCodeRange", TEST, "for (auto* t : g_live) g_ctx->InvalidateThreadCachedCodeRange(t, start, len);", "",
     ["chg indirect"]),
    ("no InvalidateCodeBuffersCodeRange", TEST, "g_ctx->InvalidateCodeBuffersCodeRange(start, len);", "", ["chg direct"],
     ["chg indirect"]),
    ("split-lock option off", TEST, 'CONFIG_STRICTINPROCESSSPLITLOCKS, "1"', 'CONFIG_STRICTINPROCESSSPLITLOCKS, "0"',
     ["split 14", "split 62"]),
    ("DestroyThread skipped", TEST, "g_ctx->DestroyThread(t);", "", ["churn", "inval"]),
    ("plain read-modify-write", EMU, "  const T v = static_cast<T>(src);\n",
     "  const T v = static_cast<T>(src);\n  if (o3 == 0 && opc == 0) { const T o = *p; __asm__ volatile(\"yield\"); *p = o + v; return o; }\n",
     ["atomics union", "atomics strict"]),
    ("plain compare-and-swap", EMU,
     "  __atomic_compare_exchange_n(reinterpret_cast<T*>(ea), &expect, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);\n",
     "  volatile T* p = reinterpret_cast<T*>(ea);\n  const T o = *p;\n  __asm__ volatile(\"yield\");\n  if (o == expect) *p = desired;\n  expect = o;\n",
     ["atomics union", "atomics strict"]),
    ("retry without the bound", HOST, "if (r->pc == now.pc && r->addr == now.addr && r->changes == now.changes) return false;", "",
     ["guest trunc_store", "guest trunc_load", "guest trunc_store under far churn"]),
    ("no retry", HOST, "return gmem_check(addr, 1, access) == 0 && retry_once(pc, addr, changes);", "(void)access;\n  return false;",
     ["guest unmix"],  # the churn cases meet a page that stopped being mixed only now and then
     ["guest churn_store under prot churn", "guest churn_inc under prot churn", "guest churn_vec under prot churn",
      "guest churn_store under map churn", "guest churn_inc under map churn", "guest churn_vec under map churn"]),
    ("misaligned path without the access check", HOST, "gmem_pin(addr, sz, access) != 0", "gmem_pin(addr, sz, 0) != 0",
     ["guest split_none", "guest split_ro"]),
    ("casp compares the low half only", EMU,
     "    const uint64_t e0 = gpr_read(ss, rs, false), e1 = gpr_read(ss, rs + 1, false);\n",
     "    const uint64_t e0 = gpr_read(ss, rs, false), e1 = esz == 8 ? *reinterpret_cast<const uint64_t*>(base + 8) : *reinterpret_cast<const uint32_t*>(base + 4);\n",
     ["atomics union", "atomics strict"]),
    ("no change record", GMEM, "__atomic_store_n(&GEN(h), GEN(h) + 1, __ATOMIC_RELAXED);", "(void)h;",
     ["guest churn_store under prot churn", "guest churn_inc under prot churn", "guest churn_vec under prot churn",
      "guest churn_store under map churn", "guest churn_inc under map churn", "guest churn_vec under map churn"]),
    ("one change record for the window", GMEM, "#define GEN(h) g_gen[h]", "#define GEN(h) g_gen[0]",
     ["guest trunc_store under far churn"]),
    ("fault inside the handler kills", HOST, "SA_SIGINFO | SA_ONSTACK | SA_NODEFER;", "SA_SIGINFO | SA_ONSTACK;", ["guest trunc_split"]),
    ("handler takes host faults", HOST, "&& g_ctx && g_ctx->IsAddressInCodeBuffer(g_thread, pc)) {", "&& g_ctx) {", ["guest hostwrite"]),
    ("received rights kept after a failed copy", HOST,
     "mach_msg_destroy(reinterpret_cast<mach_msg_header_t*>(hbuf));\n      sweep_kobject_ports();\n      return MACH_RCV_INVALID_DATA;",
     "sweep_kobject_ports();\n      return MACH_RCV_INVALID_DATA;", ["guest closed_rcv"]),
    ("failed receive copy ignored", HOST, "if (!write_guest_mem(msg_addr, hbuf, h.msgh_size)) {",
     "if (!write_guest_mem(msg_addr, hbuf, h.msgh_size) && false) {", ["guest closed_rcv"]),
    ("failed vm_allocate keeps the mapping", HOST, "    (void)guest_sys_vm_free(&g_sys, at, rlen); // unmaps, runs the hook and gives the range back\n", "",
     ["guest closed_rcv"]),
    ("failed vm_allocate result ignored", HOST, "if (!write_guest_mem(args[1], &out, 4)) {", "if (!write_guest_mem(args[1], &out, 4) && false) {",
     ["guest closed_rcv"]),
    ("failed port_allocate result ignored", HOST, "if (!write_guest_mem(args[2], &v, 4)) {", "if (!write_guest_mem(args[2], &v, 4) && false) {",
     ["guest closed_rcv"]),
    ("backpatched word refused", HOST, "!fex_mem_emu::plain_after_backpatch(insn) && ", "", ["guest tso_split under backpatch"]),
    ("half-done mprotect not invalidated", GSYS, "if (r >= 0 || r == GMEM_EIO) guest_sys_invalidate", "if (r >= 0) guest_sys_invalidate",
     ["guest eio_protect under half done mprotect"]),
    ("half-done vm_deallocate reported as a bad address", HOST, "e == EIO ? KERN_FAILURE : ", "", ["guest closed_rcv"]),
    ("plain 8 and 16 bit read-modify-write", EMU, "  const T v = static_cast<T>(src);\n",
     "  const T v = static_cast<T>(src);\n  if (sizeof(T) < 4) { const T o = *p; __asm__ volatile(\"yield\"); *p = o + v; return o; }\n",
     ["atomics strict"], ["atomics union"]),  # union mode takes no faults, so the window is missed now and then
    ("plain 8 and 16 bit compare-and-swap", EMU,
     "  __atomic_compare_exchange_n(reinterpret_cast<T*>(ea), &expect, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);\n",
     "  if (sizeof(T) < 4) {\n    volatile T* p = reinterpret_cast<T*>(ea);\n    const T o = *p;\n    __asm__ volatile(\"yield\");\n    if (o == expect) *p = desired;\n    return o;\n  }\n"
     "  __atomic_compare_exchange_n(reinterpret_cast<T*>(ea), &expect, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);\n",
     ["atomics union", "atomics strict"]),
    ("copy byte by byte", EMU, "inline void copy_once(void* d, const void* s, unsigned n) {\n",
     "inline void copy_once(void* d, const void* s, unsigned n) {\n  for (unsigned i = 0; i < n; i++) static_cast<volatile uint8_t*>(d)[i] = static_cast<const volatile uint8_t*>(s)[i];\n  return;\n",
     ["atomics union", "atomics strict"]),
]


def main():
    only = sys.argv[1:]
    unknown = set(only) - {m[0] for m in M}
    if unknown:
        print("no such mutant: %s" % ", ".join(sorted(unknown)))
        return 2
    out = os.path.join(os.environ.get("OUT", os.path.join(REPO, "build-macos", "mt")), "probes")
    bad = 0
    for name, target, old, new, red, *may in M:
        if only and name not in only:
            continue
        path = os.path.join(MLDR if target in (GMEM, GSYS) else FEX, target)
        src = open(path).read()
        if src.count(old) != 1:
            print("BAD PROBE %s: pattern occurs %d times" % (name, src.count(old)))
            return 2
        with tempfile.TemporaryDirectory(prefix="mt_probes_") as tmp:
            shutil.copy(os.path.join(FEX, EMU), tmp)
            mutant = os.path.join(tmp, target)
            open(mutant, "w").write(src.replace(old, new))
            env = dict(os.environ, OUT=out, MT_EMU_DIR=tmp)
            if target in (GMEM, GSYS):
                shutil.copytree(MLDR, os.path.join(tmp, "mldr"))
                mutant = os.path.join(tmp, "mldr", target)
                open(mutant, "w").write(src.replace(old, new))
                env["MLDR_DIR"] = os.path.dirname(mutant)
            if target == TEST:
                env["MT_SRC"] = mutant
            if target == HOST:
                env["MT_HOST_SRC"] = mutant
            b = subprocess.run([RUN], env=dict(env, MT_BUILD_ONLY="1"), capture_output=True, text=True)
            if b.returncode:
                print("BUILD FAILED %s: %s" % (name, (b.stdout + b.stderr)[-800:]))
                return 2
            fails = {}
            for i in range(RUNS):
                # the first run has every case, to see that no other one fails; the rest repeat the ones that must or may
                only_cases = "|".join(red + [c for m in may for c in m]) if i else ""
                p = subprocess.run([RUN], env=dict(env, MT_NO_BUILD="1", MT_ONLY=only_cases), capture_output=True, text=True, timeout=1500)
                for case in re.findall(r"^FAIL: ([^:]+):", p.stdout, re.M):
                    fails[case] = fails.get(case, 0) + 1
        ok = all(fails.get(c, 0) == RUNS for c in red) and set(fails) <= set(red).union(*may)
        bad += not ok
        print("%-8s %-42s %s" % ("killed" if ok else "SURVIVED", name, ", ".join("%s %d/%d" % (c, fails.get(c, 0), RUNS)
                                                                              for c in sorted(set(red) | set(fails)))), flush=True)
    print("%d mutants, %d problems" % (len([m for m in M if not only or m[0] in only]), bad))
    return 1 if bad else 0


sys.exit(main())
