#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes of the hostlib bridge: each mutant is applied to a scratch copy of the sources and tests, the named
script runs on it, and it must fail with the named check in its output (a mutant that fails for another reason, or
does not build, is an error). Run with python3 -I. Exit 1 if the baseline fails or any mutant survives.
Env: HOST_LEGS (default native here: the mutants are host-neutral) is passed on to host_legs.sh."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
MLDR = "src/startup/mldr"
M = MLDR + "/macos/hostlib/"
T = "tests/mldr/macos/hostlib"

# (name, file, old, new, script, text the failing run must print); old must occur exactly once
MUT = [
 ("hash read least significant first", M + "hl_bind.c", "v = v << 8 | p[i];", "v |= (uint64_t)p[i] << (8 * i);", "host_legs.sh", "hl_stub_verify(&img, LIB) == 1"),
 ("stub verify says 0 on a mismatch", M + "hl_bind.c", "? 1 : -1;", "? 1 : 0;", "host_legs.sh", "hl_stub_verify(&img, LIB) == -1"),
 ("a missing symbol is tolerated", M + "hl_bind.c", "dlsym(RTLD_MAIN_ONLY, name))) {", "dlsym(RTLD_MAIN_ONLY, name)) && 0) {", "host_legs.sh", 'strstr(err, "th_add")'),
 ("resolve status ignored", M + "hl_bind.c", "if (st) {", "if (0) {", "host_legs.sh", "hl_provider_open(LIB, EMU_HL_ABI_I386, res9"),
 ("slot off by one", M + "hl_bind.c", "uint32_t slot = nr - HL_NR_BASE;", "uint32_t slot = nr - HL_NR_BASE + 1;", "host_legs.sh", "hl_trap(HL_NR_BASE + (uint32_t)slot"),
 ("past the table returns 0", M + "hl_bind.c", "if (ops) ops->set_result(frame, HL_E_FAULT);\n\t\treturn HL_E_FAULT;", "if (ops) ops->set_result(frame, 0);\n\t\treturn 0;", "host_legs.sh", "hl_trap(nr, &f) == HL_E_FAULT"),
 ("the struct copy is ppc only again", M + "hl_flat.c", "\t\t\tif (h) {\n", "\t\t\tif (h && b->abi == EMU_HL_ABI_PPC32) {\n", "host_legs.sh", "*last != m + 0x5000"),
 ("a pin range recorded on failure", M + "hl_pin.h", "(void)gmem_host_sync(a, len, 0);\n\t\treturn 0;", "(void)gmem_host_sync(a, len, 0);\n\t\tp->addr[p->n] = a; p->len[p->n++] = len;\n\t\treturn 0;", "host_legs.sh", "p.n == 1"),
 ("a pin range unpinned twice", M + "hl_pin.h", "while (p->n) {\n\t\tp->n--;\n\t\t(void)gmem_host_sync(p->addr[p->n], p->len[p->n], 0);\n\t}", "for (unsigned i = p->n; i--;) (void)gmem_host_sync(p->addr[i], p->len[i], 0);", "host_legs.sh", "nlog == 4"),
 ("no undo after a partial pin failure", M + "hl_pin.h", "\t\t(void)gmem_host_sync(a, len, 0);\n\t\treturn 0;", "\t\treturn 0;", "host_legs.sh", "nlog == 3"),
 ("five ONE arguments are allowed", M + "hl_flat.c", "if (++nbuf > HL_COPY_BUFS) return refuse", "if (++nbuf > HL_COPY_BUFS + 1) return refuse", "host_legs.sh", "why[i][abi]"),
 ("the pin check ignores the access", M + "hl_pin.h", "gmem_check(a, len, (unsigned)acc)", "gmem_check(a, len, (unsigned)acc & 1)", "host_legs.sh", "!hl_pin_check(&p, P(RO_A), 8, HL_ACC_W)"),
 ("a const struct is written back", M + "hl_flat.c", "		if (!(b->p[si[k]].acc & HL_ACC_W)) continue;\n", "", "host_legs.sh", "rd32(0x1500) == 0x11"),
 ("the stub datum is read at the wrong base", M + "hl_bind.c", "img->host_base + at", "at", "host_legs.sh", "hl_stub_verify(&img, LIB) == 1"),
 ("the stub datum check covers 1 byte", M + "hl_bind.c", "gmem_check(host, 8, HL_ACC_R)", "gmem_check(host, 1, HL_ACC_R)", "host_legs.sh", "hl_stub_verify(&img, LIB) == 1"),
 ("the stub datum check asks for write", M + "hl_bind.c", "gmem_check(host, 8, HL_ACC_R)", "gmem_check(host, 8, HL_ACC_W)", "host_legs.sh", "hl_stub_verify(&img, LIB) == 1"),
 ("only the low 32 hash bits are compared", M + "hl_bind.c", "v == hl_abi_hash(lib)", "(uint32_t)v == (uint32_t)hl_abi_hash(lib)", "host_legs.sh", "hl_stub_verify(&img, LIB) == -1"),
 ("a NULL resolve is accepted", M + "hl_bind.c", '\tif (!resolve) { snprintf(err, en, "no provider resolve step"); return -1; }\n', "", "host_legs.sh", 'strstr(err, "no provider resolve step")'),
 ("the provider is looked up with RTLD_SELF", M + "hl_bind.c", "dlsym(RTLD_MAIN_ONLY, name))", "dlsym(RTLD_SELF, name))", "host_legs.sh", 'strstr(err, "write")'),
 ("the wrong ABI is stored for the table", M + "hl_bind.c", "t->abi = abi;", "t->abi = EMU_HL_ABI_X86_64;", "host_legs.sh", "f.mark == EMU_HL_ABI_I386 + 1"),
 ("a ppc array is swapped as one value", M + "hl_flat.c", "const unsigned w = (arr ? ty(b->lib, ft->ref) : ft)->size[EMU_HL_ABI_PPC32];\n\t\tif (w > 1)\n\t\t\tfor (uint32_t e = 0; e < (arr ? ft->count : 1); e++)", "const unsigned w = ft->size[EMU_HL_ABI_PPC32];\n\t\tif (w > 1)\n\t\t\tfor (uint32_t e = 0; e < (arr ? 1 : 1); e++)", "host_legs.sh", 'ppc("th_planes", 0x4200'),
 ("the last element of a ppc array is not swapped", M + "hl_flat.c", "e < (arr ? ft->count : 1)", "e < (arr ? ft->count - 1 : 1)", "host_legs.sh", 'ppc("th_planes", 0x4200'),
 ("an array of 2-byte elements is accepted", M + "hl_flat.c", "int4(ty(l, ft->ref), abi)) continue;", "ty(l, ft->ref)->size[abi] <= 4) continue;", "host_legs.sh", "r_arr16:"),
 ("an array of unknown length is accepted", M + "hl_flat.c", '\t\t\tif (!ft->count) return "array of unknown length";\n', "", "host_legs.sh", "r_arr0:"),
 ("the table array count is off by one", T + "/gen/trivial.c", "{ EMU_HL_ARRAY, EMU_HL_F_SAME, 5, 0, 3, { 12, 12, 12 }", "{ EMU_HL_ARRAY, EMU_HL_F_SAME, 5, 0, 2, { 12, 12, 12 }", "host_legs.sh", 'ppc("th_planes", 0x4200'),
 ("an array's i386 alignment is wrong", T + "/gen/trivial.c", "{ 12, 12, 12 }, { 4, 4, 4 }, 265 /* unsigned int[3] */", "{ 12, 12, 12 }, { 1, 4, 4 }, 265 /* unsigned int[3] */", "host_legs.sh", "gen/trivial.c differs"),
 ("an array of 16 is over the limit", M + "hl_flat.c", "if (n > HL_COPY_MAX / p->size) return", "if (n >= HL_COPY_MAX / p->size) return", "host_legs.sh", 'th("th_rects", 3, 0x7000u, n, 0x1000u) == 0'),
 ("an array of 17 is under the limit", M + "hl_flat.c", "if (n > HL_COPY_MAX / p->size) return", "if (n > HL_COPY_MAX / p->size + 1) return", "host_legs.sh", 'th("th_rects", 3, 0x7000u, n, 0x1000u) == HL_E_LIMIT'),
 ("the limit hides a NULL array", M + "hl_flat.c", "if (!a[i]) { v[i] = 0; continue; } /* NULL goes to the provider whatever the count: it answers first */\n\t\t\tif (n > HL_COPY_MAX / p->size) return HL_E_LIMIT;", "if (n > HL_COPY_MAX / p->size) return HL_E_LIMIT;\n\t\t\tif (!a[i]) { v[i] = 0; continue; }", "host_legs.sh", 'th("th_rects", 3, 0u, 1u, 0x1000u) == -1 && th("th_rects", 3, 0u, 17u, 0x1000u) == -1'),
 ("a zero count translates the pointer", M + "hl_flat.c", "\t\t\tif (!n) { v[i] = 0; continue; } /* no guest memory is read for nothing */\n", "", "host_legs.sh", 'th("th_rects", 3, WIN + 0x1000, 0u, 0x1000u) == 0'),
 ("only the first element of a counted array is copied", M + "hl_flat.c", "memcpy(sb[ns], h, (size_t)n * p->size);", "memcpy(sb[ns], h, p->size);", "host_legs.sh", 'th("th_rects", 3, 0x7000u, n, 0x1000u) == 0'),
 ("the elements of a ppc array are not all swapped", M + "hl_flat.c", "for (uint32_t e = 0; e < n; e++) swap_param", "for (uint32_t e = 0; e < 1; e++) swap_param", "host_legs.sh", 'ppc("th_rects", 0x4400, 16, 0x1200, 0) == 0'),
 ("an array of empty structs is accepted", M + "hl_flat.c", '\t\t\t\telse if (!pt->size[abi]) why = "array of empty structs";\n', "", "host_legs.sh", "r_sempty:"),
 ("an output array of structs is accepted", M + "hl_flat.c", "if (p->acc != HL_ACC_R) why", "if (0) why", "host_legs.sh", "r_structarr:"),
 ("an array count is multiplied in 32 bits", M + "hl_flat.c", "if (n > HL_COPY_MAX / p->size) return HL_E_LIMIT;\n\t\t\tif (!n)", "if ((uint32_t)(n * p->size) > HL_COPY_MAX) return HL_E_LIMIT;\n\t\t\tif (!n)", "host_legs.sh", 'th("th_rects", 3, 0x7000u, 0x10000001u, 0x1000u) == HL_E_LIMIT'),
 ("an input array is checked for write access", M + "hl_flat.c", "h = hl_g2h(a[i], (uint64_t)n * p->size, HL_ACC_R);", "h = hl_g2h(a[i], (uint64_t)n * p->size, HL_ACC_R | HL_ACC_W);", "host_legs.sh", 'th("th_rects", 3, RO_LO, 16u, 0x1000u) == 0'),
 ("a count argument one past the last is accepted", M + "hl_flat.c", "cnt->value > ft->count)", "cnt->value > ft->count + 1)", "host_legs.sh", "r_scntpast:"),
 ('a field of another type is accepted', T + "/hostlib_gen_check.py", 'ok = decl[0] in CANON and len(decl) > 1', 'ok = len(decl) > 1', "gen_check_test.sh", 'not refused by name: uint32_t n; float f'),
 ('a declarator that is not a name is accepted', T + "/hostlib_gen_check.py", 'ok = ok and IDENT.fullmatch(dd[0]) and (len(dd) == 1 or arr)', 'ok = ok', "gen_check_test.sh", 'not refused by name: uint32_t n, off[3]; int32_t *row'),
 ('a const void pointer loses its const', T + "/hostlib_gen_check.py", 'return "const " * const + CANON', 'return "const " * (const and base != "void") + CANON', "gen_check_test.sh", 'synthetic table: no const void pointer'),
 ('the tag of a typedef struct is not an alias', T + "/hostlib_gen_check.py", 'for a in ([tdef] if tdef else []) + (["struct " + tag] if tag else []):', 'for a in ([tdef] if tdef else []) + (["struct " + tag] if tag and not tdef else []):', "gen_check_test.sh", 'no table written for the synthetic library'),
 ('comments are kept by the preprocessor', T + "/hostlib_gen_check.py", '"-E", "-P", "-nostdinc"', '"-E", "-P", "-C", "-nostdinc"', "gen_check_test.sh", 'two fields in one declaration'),
 ('an octal array length is read as decimal', T + "/hostlib_gen_check.py", 'counts.get(n) if a else None', '([int(a)] * 3 if a.isdigit() else counts.get(n)) if a else None', "gen_check_test.sh", 'an octal length 010 is 8'),
 ('a macro array length is read as 1', T + "/hostlib_gen_check.py", 'counts.get(n) if a else None', '([int(a.rstrip("u")) if a.rstrip("u").isdigit() else 1] * 3) if a else None', "gen_check_test.sh", 'a function-like macro length 2'),
 ('a static inline function is a declaration', T + "/hostlib_gen_check.py", ' or d[:2] == ["static", "inline"]', '', "gen_check_test.sh", 'no table written for the synthetic library'),
 ('a _Static_assert is a declaration', T + "/hostlib_gen_check.py", 'd[0] == "_Static_assert" or ', '', "gen_check_test.sh", 'no table written for the synthetic library'),
 ('a result other than int32_t is accepted', T + "/hostlib_gen_check.py", 'if d[:p - 1] != ["int32_t"]:', 'if 0:', "gen_check_test.sh", 'not refused by name: uint32_t sy_wide'),
 ('a struct by value is accepted', T + "/hostlib_gen_check.py", ' or base in structs and not ptr', '', "gen_check_test.sh", 'not refused by name: int32_t sy_val'),
 ('an array of length 0 is accepted', T + "/hostlib_gen_check.py", ' or 0 in nums', '', "gen_check_test.sh", 'not refused by name: uint32_t n, off[3]; int32_t row[0]'),
 ('a pointer to a pointer is accepted', T + "/hostlib_gen_check.py", 't = t[:len(t) - ptr]', 't = [x for x in t if x != "*"]', "gen_check_test.sh", 'not refused by name: int32_t sy_pp'),
 ('a failed preprocessor is ignored', T + "/hostlib_gen_check.py", '            if r.returncode:\n                die("%s: the preprocessor failed', '            if 0:\n                die("%s: the preprocessor failed', "gen_check_test.sh", 'not refused by name: #include <stddef.h>'),
 ('an array declared with a second bracket is accepted', T + "/hostlib_gen_check.py", 'and nest(dd[2:-1]) >= 0', '', "gen_check_test.sh", 'not refused by name: uint32_t n, off[3]; int32_t row[2][2]'),
 ('the header is not compared between the ABIs', T + "/hostlib_gen_check.py", 'if toks != out[0][1]:', 'if False:', "gen_check_test.sh", 'a field under #ifdef __LP64__ was accepted'),
 ('the ppc preprocessor is left out of the comparison', T + "/hostlib_gen_check.py", 'abi_compilers("-D__STDC_VERSION__=201112L") + HOST:', 'abi_compilers("-D__STDC_VERSION__=201112L")[:2] + HOST:', "gen_check_test.sh", 'a field under #ifdef __BIG_ENDIAN__ was accepted'),
 ('a struct that differs between the ABIs is accepted', T + "/hostlib_gen_check.py", 'if any(a[:2] != ab[0][:2] or a[2] != ab[0][2] for a in ab):', 'if False:', "gen_check_test.sh", 'a size that depends on the pointer size was not named'),
 ('an array length that differs between the ABIs is accepted', T + "/hostlib_gen_check.py", 'if c and len(set(c)) != 1:', 'if False:', "gen_check_test.sh", 'a length that depends on the pointer size was not named'),
 ("the host's preprocessor is left out of the comparison", T + "/hostlib_gen_check.py", '+ HOST:', ':', "gen_check_test.sh", 'a field under #if __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ > 1060 was accepted'),
]

def sh(cmd, env, cwd):
    return subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=1800)

def scratch():
    d = tempfile.mkdtemp(prefix="hlprobe.")
    for rel in (MLDR + "/macos", MLDR + "/emu", T, "tests/mldr/macos/winalloc_test.c"):
        src, dst = os.path.join(ROOT, rel), os.path.join(d, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.isdir(src):
            shutil.copytree(src, dst, ignore=shutil.ignore_patterns("libcxx", "libcxxabi", "libdispatch", "libsystem", "dyld-port", "machsrv", "*.o"))
        else:
            shutil.copy(src, dst)
    return d

def main():
    env = dict(os.environ, HOST_LEGS=os.environ.get("HOST_LEGS", "native"))
    d = scratch()
    try:
        env["SRC_ROOT"] = d
        r = sh(["bash", os.path.join(d, T, "host_legs.sh")], env, d)
        if r.returncode != 0:
            print("baseline FAILED\n" + r.stdout[-3000:]); return 1
        print("baseline ok")
    finally:
        shutil.rmtree(d, ignore_errors=True)
    survived = 0
    for name, rel, old, new, script, want in MUT:
        d = scratch()
        try:
            p = os.path.join(d, rel)
            s = open(p).read()
            if s.count(old) != 1:
                print("ERROR %s: pattern occurs %d times" % (name, s.count(old))); survived += 1; continue
            open(p, "w").write(s.replace(old, new))
            env["SRC_ROOT"] = d
            r = sh(["bash", os.path.join(d, T, script)], env, d)
            if r.returncode == 0:
                print("SURVIVED %s" % name); survived += 1
            elif want not in r.stdout:
                print("ERROR %s: failed, but not at %r\n%s" % (name, want, r.stdout[-1500:])); survived += 1
            else:
                print("killed   %s (%s: %s)" % (name, script, want))
        finally:
            shutil.rmtree(d, ignore_errors=True)
    print("%d mutants, %d not killed" % (len(MUT), survived))
    return 1 if survived else 0

sys.exit(main())
