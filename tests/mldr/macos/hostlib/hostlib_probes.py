#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes of the hostlib bridge: each mutant is applied to a scratch copy of the sources and tests, the named
script runs on it, and it must fail with the named check in its output (a mutant that fails for another reason, or
does not build, is an error). Run with python3 -I. Exit 1 if the baseline fails or any mutant survives.
Env: HOST_LEGS (default native here: the mutants are host-neutral) is passed on to host_legs.sh. ONLY=script.sh runs that
script's mutants alone, with that script as the baseline (hostlib_run.sh also needs PPC_LIBS, see its header)."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
MLDR = "src/startup/mldr"
M = MLDR + "/macos/hostlib/"
T = "tests/mldr/macos/hostlib"

# (name, file, old, new, script, text the failing run must print); old must occur exactly once
MUT = [
 ("hash read least significant first", M + "hl_bind.c", "v = v << 8 | p[i];", "v |= (uint64_t)p[i] << (8 * i);", "host_legs.sh", "hl_stub_verify(&img, &TAB) == 1"),
 ("stub verify says 0 on a mismatch", M + "hl_bind.c", "? 1 : -1;", "? 1 : 0;", "host_legs.sh", "hl_stub_verify(&img, &TAB) == -1"),
 ("a missing symbol is tolerated", M + "hl_bind.c", "dlsym(RTLD_MAIN_ONLY, name))) {", "dlsym(RTLD_MAIN_ONLY, name)) && 0) {", "host_legs.sh", 'strstr(err, "th_add")'),
 ("resolve status ignored", M + "hl_bind.c", "if (st) {", "if (0) {", "host_legs.sh", "open1(LIB, EMU_HL_ABI_I386, res9"),
 ("slot off by one", M + "hl_bind.c", "slot = off % HL_LIB_SLOTS;", "slot = off % HL_LIB_SLOTS + 1;", "host_legs.sh", "hl_trap(HL_LIB_BASE(IDX) + (uint32_t)slot"),
 ("past the table returns 0", M + "hl_bind.c", "if (ops) ops->set_result(frame, HL_E_FAULT);\n\t\treturn HL_E_FAULT;", "if (ops) ops->set_result(frame, 0);\n\t\treturn 0;", "host_legs.sh", "hl_trap(nr, &f) == HL_E_FAULT"),
 ("the struct copy is ppc only again", M + "hl_flat.c", "\t\t\tif (h) {\n", "\t\t\tif (h && b->abi == EMU_HL_ABI_PPC32) {\n", "host_legs.sh", "*last != m + 0x5000"),
 ("a pin range recorded on failure", M + "hl_pin.h", "(void)gmem_host_sync(a, len, 0);\n\t\treturn 0;", "(void)gmem_host_sync(a, len, 0);\n\t\tp->addr[p->n] = a; p->len[p->n++] = len;\n\t\treturn 0;", "host_legs.sh", "p.n == 1"),
 ("a pin range unpinned twice", M + "hl_pin.h", "while (p->n) {\n\t\tp->n--;\n\t\t(void)gmem_host_sync(p->addr[p->n], p->len[p->n], 0);\n\t}", "for (unsigned i = p->n; i--;) (void)gmem_host_sync(p->addr[i], p->len[i], 0);", "host_legs.sh", "nlog == 4"),
 ("no undo after a partial pin failure", M + "hl_pin.h", "\t\t(void)gmem_host_sync(a, len, 0);\n\t\treturn 0;", "\t\treturn 0;", "host_legs.sh", "nlog == 3"),
 ("five ONE arguments are allowed", M + "hl_flat.c", "if (++nbuf > HL_COPY_BUFS) return refuse", "if (++nbuf > HL_COPY_BUFS + 1) return refuse", "host_legs.sh", "why[i][abi]"),
 ("the pin check ignores the access", M + "hl_pin.h", "gmem_check(a, len, (unsigned)acc)", "gmem_check(a, len, (unsigned)acc & 1)", "host_legs.sh", "!hl_pin_check(&p, P(RO_A), 8, HL_ACC_W)"),
 ("a const struct is written back", M + "hl_flat.c", "		if (!(b->p[si[k]].acc & HL_ACC_W)) continue;\n", "", "host_legs.sh", "rd32(0x1500) == 0x11"),
 ("the stub datum is read at the wrong base", M + "hl_bind.c", "img->host_base + at", "at", "host_legs.sh", "hl_stub_verify(&img, &TAB) == 1"),
 ("the stub datum check covers 1 byte", M + "hl_bind.c", "gmem_check(host, 8, HL_ACC_R)", "gmem_check(host, 1, HL_ACC_R)", "host_legs.sh", "hl_stub_verify(&img, &TAB) == 1"),
 ("the stub datum check asks for write", M + "hl_bind.c", "gmem_check(host, 8, HL_ACC_R)", "gmem_check(host, 8, HL_ACC_W)", "host_legs.sh", "hl_stub_verify(&img, &TAB) == 1"),
 ("only the low 32 hash bits are compared", M + "hl_bind.c", "v == hl_abi_hash(t->lib, HL_LIB_BASE(t->index))", "(uint32_t)v == (uint32_t)hl_abi_hash(t->lib, HL_LIB_BASE(t->index))", "host_legs.sh", "hl_stub_verify(&img, &TAB) == -1"),
 ("a NULL open step is accepted", M + "hl_bind.c", '\t\tif (!d->open) { snprintf(err, en, "%s: no provider open step", name); goto fail; }\n', "", "host_legs.sh", 'strstr(err, "no provider open step")'),
 ("the provider is looked up with RTLD_SELF", M + "hl_bind.c", "dlsym(RTLD_MAIN_ONLY, name))", "dlsym(RTLD_SELF, name))", "host_legs.sh", 'strstr(err, "write")'),
 ("the wrong ABI is stored for the table", M + "hl_bind.c", "t->abi = abi;", "t->abi = EMU_HL_ABI_X86_64;", "host_legs.sh", "f.mark == EMU_HL_ABI_I386 + 1"),
 ("a ppc array is swapped as one value", M + "hl_flat.c", "const unsigned w = (arr ? ty(b->lib, ft->ref) : ft)->size[EMU_HL_ABI_PPC32];\n\t\tif (w > 1)\n\t\t\tfor (uint32_t e = 0; e < (arr ? ft->count : 1); e++)", "const unsigned w = ft->size[EMU_HL_ABI_PPC32];\n\t\tif (w > 1)\n\t\t\tfor (uint32_t e = 0; e < (arr ? 1 : 1); e++)", "host_legs.sh", 'ppc("th_planes", 0x4200'),
 ("the last element of a ppc array is not swapped", M + "hl_flat.c", "e < (arr ? ft->count : 1)", "e < (arr ? ft->count - 1 : 1)", "host_legs.sh", 'ppc("th_planes", 0x4200'),
 ("an array of 2-byte elements is accepted", M + "hl_flat.c", "int4(ty(l, ft->ref), abi)) continue;", "ty(l, ft->ref)->size[abi] <= 4) continue;", "host_legs.sh", "r_arr16:"),
 ("an array of unknown length is accepted", M + "hl_flat.c", '\t\t\tif (!ft->count) return "array of unknown length";\n', "", "host_legs.sh", "r_arr0:"),
 ("the table array count is off by one", T + "/gen/trivial.c", "{ EMU_HL_ARRAY, EMU_HL_F_SAME, 5, 0, 3, { 12, 12, 12 }", "{ EMU_HL_ARRAY, EMU_HL_F_SAME, 5, 0, 2, { 12, 12, 12 }", "host_legs.sh", 'ppc("th_planes", 0x4200'),
 ("an array's i386 alignment is wrong", T + "/gen/trivial.c", "{ 12, 12, 12 }, { 4, 4, 4 }, 312 /* unsigned int[3] */", "{ 12, 12, 12 }, { 1, 4, 4 }, 312 /* unsigned int[3] */", "host_legs.sh", "gen/trivial.c differs"),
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
 ('a host-only function is accepted in the table', T + "/hostlib_gen_check.py", 'if n in HOST_ONLY:\n                die("fn %s: a host-only', 'if 0:\n                die("fn %s: a host-only', 'gen_check_test.sh', 'a host-only name was not named'),
 ('a repeated fn line is accepted', T + "/hostlib_gen_check.py", 'if n in anns:\n                die("fn %s: twice"', 'if 0:\n                die("fn %s: twice"', 'gen_check_test.sh', 'a repeated fn line was not named'),
 ('an annotation on a value argument is accepted', T + "/hostlib_gen_check.py", 'if not ptypes[k - 1].endswith("*") or kind == "string" and', 'if kind == "string" and', 'gen_check_test.sh', 'a rule was not applied: 4:in -> 1:out'),
 ('string on a pointer that is not const char is accepted', T + "/hostlib_gen_check.py", ' or kind == "string" and ptypes[k - 1] != "const char *":', ':', 'gen_check_test.sh', "the rule 'is on argument 5' was not named"),
 ('a count naming a pointer argument is accepted', T + "/hostlib_gen_check.py", ' or ptypes[n - 1] != "unsigned int"):', '):', 'gen_check_test.sh', "the rule 'is not another uint32 value' was not named for 2:count=3 -> 2:count=4"),
 ('a count past the last argument is accepted', T + "/hostlib_gen_check.py", '(not 1 <= n <= len(ptypes) or ptypes[n - 1]', '(ptypes[n - 1]', 'gen_check_test.sh', "the rule 'is not another uint32 value' was not named for 2:count=3 -> 2:count=9"),
 ('a function without an fn line is accepted in the model', T + "/hostlib_gen_check.py", 'if n not in anns:\n                die("%s: %s has no fn line', 'if 0:\n                die("%s: %s has no fn line', 'gen_check_test.sh', "the rule 'no fn line' was not named"),
 ('--model skips exports_check silently', T + "/hostlib_gen_check.py", 'print("skipped: exports_check', 'print("(exports_check', 'gen_check_test.sh', 'did not say that it skips exports_check'),
 ('a missing provider source is skipped without --model', T + "/hostlib_gen_check.py", '(() if MODEL else (LIB + ".c",))', '()', 'gen_check_test.sh', 'a missing synth.c was not named'),
 ('a dh_host_resolve line in libdarlinghost.hostlib', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_sync\n', 'fn dh_sync\nfn dh_host_resolve\n', "host_legs.sh", 'a host-only function never goes in the table'),
 ('an annotation on argument 9 of dh_map', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_map 5:out 6:out 7:out', 'fn dh_map 5:out 6:out 7:out 9:out', "host_legs.sh", 'names argument 9 of 7'),
 ('two fields of dh_present_desc shrink to 2 bytes', "src/desktop-integration/darlinghost/include/darlinghost.h", 'uint32_t w, h, stride_px, scale_pct, flags;', 'uint32_t w, h, stride_px; int16_t scale_pct, flags;', "host_legs.sh", 'does not compile for i386'),
 ('a host-only function in the header is accepted', T + '/hostlib_gen_check.py', 'if n in HOST_ONLY:\n            die("%s declares', 'if 0:\n            die("%s declares', 'gen_check_test.sh', 'not refused by name: int32_t dh_host_resolve'),
 ('a const pointer may be annotated out', T + "/hostlib_gen_check.py", 'if const and ("out" in have or "inout" in have):', 'if False:', 'gen_check_test.sh', 'a rule was not applied: 4:in -> 4:out'),
 ('an in on a non-const pointer is accepted', T + "/hostlib_gen_check.py", 'if not const and ("in" in have or not', 'if not const and (False and not', 'gen_check_test.sh', 'a rule was not applied: 2:out -> 2:in'),
 ('an in together with out is accepted', T + "/hostlib_gen_check.py", '("in" in have or not {"out", "inout"} & set(have))', '(not {"out", "inout"} & set(have))', 'gen_check_test.sh', 'a rule was not applied: 2:out -> 2:out 2:in'),
 ('a void pointer needs no count', T + "/hostlib_gen_check.py", 'several = base in ("void", "char", "unsigned char") or base', 'several = base', 'gen_check_test.sh', 'a rule was not applied: 3:count=4  -> '),
 ('a plural struct pointer needs no count', T + "/hostlib_gen_check.py", 'or base in structs and nm.endswith("s")', 'or False', 'gen_check_test.sh', 'a rule was not applied: 2:count=3 4:in -> 4:in'),
 ('a count may name any argument', T + "/hostlib_gen_check.py", 'if "count" in have and not COUNT_NAME.search(names[have["count"] - 1]):', 'if False:', 'gen_check_test.sh', 'a header rule was not applied: uint32_t n_rs, const struct sy_oct'),
 ('the library name is not checked against the file name', T + "/hostlib_gen_check.py", 'if NAME != LIB or SONAME', 'if SONAME', 'gen_check_test.sh', 'a rule was not applied: library synth -> library other'),
 ('the soname is not checked against the file name', T + "/hostlib_gen_check.py", 'or SONAME != "%s.dylib" % (LIB if LIB.startswith("lib") else "lib" + LIB):', ':', 'gen_check_test.sh', 'a rule was not applied: soname libsynth.dylib -> soname synth.dylib'),
 ('library darlinghost in libdarlinghost.hostlib', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'library libdarlinghost', 'library darlinghost', 'host_legs.sh', 'must follow from the file name'),
 ('soname darlinghost.dylib in libdarlinghost.hostlib', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'soname libdarlinghost.dylib', 'soname darlinghost.dylib', 'host_legs.sh', 'must follow from the file name'),
 ('hl_slots.h gives libdarlinghost no index', M + "hl_slots.h", '#define HL_LIB_LIBDARLINGHOST 0u', '#define HL_LIB_LIBDARLINGHOSTX 0u', 'host_legs.sh', 'hl_slots.h gives no index to library libdarlinghost'),
 ('dh_present rects without a count', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_present 4:count=5 6:count=7', 'fn dh_present 4:count=5', 'host_legs.sh', 'dh_present: argument 6'),
 ('dh_readback count naming the stride', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_readback 3:out 3:count=4 6:out 7:out 8:out', 'fn dh_readback 3:out 3:count=5 6:out 7:out 8:out', 'host_legs.sh', 'not the one after the pointer'),
 ('dh_audio_clock out marked in', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_audio_clock 3:out', 'fn dh_audio_clock 3:in', 'host_legs.sh', 'is not const'),
 ('dh_window_create const struct marked out', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_window_create 3:out', 'fn dh_window_create 3:out 2:out', 'host_legs.sh', 'is const'),
 ("the host's preprocessor is left out of the comparison", T + "/hostlib_gen_check.py", '+ HOST:', ':', 'gen_check_test.sh', 'a field under #if __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ > 1060 was accepted'),
 ('a count may name an argument that is not the one after its pointer', T + "/hostlib_gen_check.py", 'if "count" in have and have["count"] != i + 1:', 'if False:', 'gen_check_test.sh', "the rule 'not the one after the pointer' was not named"),
 ('a singular struct pointer may take a count', T + "/hostlib_gen_check.py", 'if "count" in have and base in structs and not nm.endswith("s"):', 'if False:', 'gen_check_test.sh', 'a header rule was not applied: const sy_rect *rs, uint32_t n_rs'),
 ('dh_present counts its pixels by n_rects', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_present 4:count=5 6:count=7', 'fn dh_present 4:count=7 6:count=7', 'host_legs.sh', 'not the one after the pointer'),
 ('dh_present counts its rects by buf_bytes', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_present 4:count=5 6:count=7', 'fn dh_present 4:count=5 6:count=5', 'host_legs.sh', 'not the one after the pointer'),
 ('dh_vdec_submit counts its single record', "src/startup/mldr/emu/hostlib/libdarlinghost.hostlib", 'fn dh_vdec_submit 4:count=5', 'fn dh_vdec_submit 3:count=5 4:count=5', 'host_legs.sh', 'not the one after the pointer'),
 ('a libdarlinghost struct has a wrong i386 alignment', "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '{ 40, 40, 40 }, { 4, 4, 4 }, 2380 /* dh_window_desc */', '{ 40, 40, 40 }, { 1, 4, 4 }, 2380 /* dh_window_desc */', 'host_legs.sh', 'gen/libdarlinghost.c differs'),
 ('a libdarlinghost function is dropped from the table (checker)', "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '\t{ 3536 /* dh_window_set */, 65, 36, 1 },\n', '', 'host_legs.sh', 'gen/libdarlinghost.c differs'),
 ('a libdarlinghost function is dropped from the table (dump)', "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '\t{ 3536 /* dh_window_set */, 65, 36, 1 },\n', '', 'dump_check.sh', "the table's functions differ from the fn lines"),
 ('the libdarlinghost table is out of order', "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '\t{ 3144 /* dh_audio_clock */, 0, 0, 1 },\n\t{ 3159 /* dh_audio_close */, 5, 1, 0 },\n', '\t{ 3159 /* dh_audio_close */, 5, 1, 0 },\n\t{ 3144 /* dh_audio_clock */, 0, 0, 1 },\n', 'dump_check.sh', 'hl_dump refused the table'),
 ('a host-only name takes the place of dh_audio_write in the table', "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '"dh_audio_write\\0"', '"dh_bs_check_in\\0"', 'dump_check.sh', 'a host-only name is in the table'),
 ('the ABI hash is zero', "src/startup/mldr/macos/hostlib/hl_abi_hash.h", 'uint64_t h = 0xcbf29ce484222325ull;', 'uint64_t h = 0xcbf29ce484222325ull; if (h) return 0;', 'dump_check.sh', 'no ABI hash'),
 ('the ABI hash is the same for every library', "src/startup/mldr/macos/hostlib/hl_abi_hash.h", 'uint64_t h = 0xcbf29ce484222325ull;', 'uint64_t h = 0xcbf29ce484222325ull; if (h) return 1;', 'dump_check.sh', "the ABI hash is the test library's"),
 ("dh_present's count becomes a plain in", "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '\t{ 6, EMU_HL_A_COUNT_ARG, 7 },', '\t{ 6, EMU_HL_A_IN, 0 },', 'dh_bind_run.sh', 'shape of dh_present'),
 ("dh_audio_open's struct becomes out only", "src/startup/mldr/emu/hostlib/gen/libdarlinghost.c", '\t{ 2, EMU_HL_A_INOUT, 0 },', '\t{ 2, EMU_HL_A_OUT, 0 },', 'dh_bind_run.sh', 'shape of dh_audio_open'),
 ('a NULL struct pointer is a fault', "src/startup/mldr/macos/hostlib/hl_flat.c", 'if (!h && a[i]) return HL_E_FAULT;', 'if (!h) return HL_E_FAULT;', 'dh_bind_run.sh', 'call(abi, "dh_window_set"'),
 ('the i386 stack read checks one word too few', "src/startup/mldr/macos/hostlib/hl_flat.c", 'hl_g2h((uint64_t)esp + 4, 4u * n, HL_ACC_R)', 'hl_g2h((uint64_t)esp + 4, 4u * (n - 1), HL_ACC_R)', "dh_bind_run.sh", 'dh_readback", (void *)dh_readback, a) == HL_E_FAULT'),
 ('the i386 arguments start one word late', "src/startup/mldr/macos/hostlib/hl_flat.c", 'hl_g2h((uint64_t)esp + 4, 4u * n, HL_ACC_R)', 'hl_g2h((uint64_t)esp + 8, 4u * n, HL_ACC_R)', "dh_bind_run.sh", 'seen.v[3] == n'),
 ('the x86_64 stack read checks 4 bytes of 8', "src/startup/mldr/macos/hostlib/hl_abi.c", 'hl_g2h(g, 8, HL_ACC_R)', 'hl_g2h(g, 4, HL_ACC_R)', "dh_bind_run.sh", 'dh_readback", (void *)dh_readback, a) == HL_E_FAULT'),
 ('the x86_64 stack arguments start one word late', "src/startup/mldr/macos/hostlib/hl_abi.c", '8 * (i - HL_X64_REGS + 1)', '8 * (i - HL_X64_REGS + 2)', "dh_bind_run.sh", 'seen.v[3] == n'),
 ('16 rects are over the limit', "src/startup/mldr/macos/hostlib/hl_flat.c", 'if (n > HL_COPY_MAX / p->size) return HL_E_LIMIT;', 'if (n >= HL_COPY_MAX / p->size) return HL_E_LIMIT;', "dh_bind_run.sh", 'seen.v[3] == n'),
 ('17 rects are under the limit', "src/startup/mldr/macos/hostlib/hl_flat.c", 'if (n > HL_COPY_MAX / p->size) return HL_E_LIMIT;', 'if (n > HL_COPY_MAX / p->size + 1) return HL_E_LIMIT;', "dh_bind_run.sh", 'HL_E_LIMIT && seen.calls == 0'),
 ('the rect array is checked as one element', "src/startup/mldr/macos/hostlib/hl_flat.c", 'hl_g2h(a[i], (uint64_t)n * p->size, HL_ACC_R)', 'hl_g2h(a[i], (uint64_t)p->size, HL_ACC_R)', "dh_bind_run.sh", 'dh_present", (void *)dh_present, a) == HL_E_FAULT'),
 ('only the first rect is swapped on ppc', "src/startup/mldr/macos/hostlib/hl_flat.c", 'for (uint32_t e = 0; e < n; e++) swap_param', 'for (uint32_t e = 0; e < 1; e++) swap_param', "dh_bind_run.sh", 'seen.sum == want_sum'),
 ('an in struct is not swapped on ppc', "src/startup/mldr/macos/hostlib/hl_flat.c", 'if (b->abi == EMU_HL_ABI_PPC32) swap_param(b, i, sb[ns]);', 'if (0) swap_param(b, i, sb[ns]);', "dh_bind_run.sh", 'seen.pdv[0] == 100'),
 ('an out struct is not swapped back on ppc', "src/startup/mldr/macos/hostlib/hl_flat.c", 'if (b->abi == EMU_HL_ABI_PPC32) swap_param(b, si[k], sb[k]);', 'if (0) swap_param(b, si[k], sb[k]);', "dh_bind_run.sh", 'get(abi, 0x6400 + 12) == 555'),
 ('out fields are not copied back', "src/startup/mldr/macos/hostlib/hl_flat.c", 'memcpy(g, sb[k], b->p[si[k]].size);', '(void)g;', "dh_bind_run.sh", 'get(abi, 0x6400 + 12) == 555'),
 ('out fields are not copied back after a nonzero status', "src/startup/mldr/macos/hostlib/hl_flat.c", 'for (unsigned k = 0; k < ns; k++) {\n\t\tif (!(b->p[si[k]].acc', 'for (unsigned k = 0; rc == 0 && k < ns; k++) {\n\t\tif (!(b->p[si[k]].acc', "dh_bind_run.sh", 'ok && m[0x6000'),
 # B3, hostlib_run.sh (the ppc leg): the host's own side of the bridge
 ("the ppc trap clears CR0.SO as succeed() does", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "cpu->gpr[3] = f.r[3];\n\tcpu->pc += 4;", "cpu->gpr[3] = f.r[3];\n\tcpu->cr &= ~0x10000000u;\n\tcpu->pc += 4;", "hostlib_run.sh", "so kept 00000000"),
 ("the ppc trap does not skip the trap instruction", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "\tcpu->pc += 4;\n\treturn EMU_PPC_CONTINUE;\n}\n\n#define PPCG_BRIDGE_VERIFY", "\treturn EMU_PPC_CONTINUE;\n}\n\n#define PPCG_BRIDGE_VERIFY", "hostlib_run.sh", "ppc interpreter: status"),
 ("the ppc result goes in r4", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "cpu->gpr[3] = f.r[3];", "cpu->gpr[4] = f.r[3];", "hostlib_run.sh", "ppc interpreter: status"),
 ("the ppc host does not swap a struct on the way in", M + "hl_flat.c", "if (b->abi == EMU_HL_ABI_PPC32) swap_param(b, i, sb[ns]);", "if (0) swap_param(b, i, sb[ns]);", "hostlib_run.sh", "ppc interpreter: status"),
 ("the ppc host does not swap a struct on the way out", M + "hl_flat.c", "if (b->abi == EMU_HL_ABI_PPC32) swap_param(b, si[k], sb[k]);", "if (0) swap_param(b, si[k], sb[k]);", "hostlib_run.sh", "ppc interpreter: status"),
 ("the stub hash is not checked at load", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "int r_ = ppcg_bridge_verify(img, guest, main_); if (r_ < 0)", "int r_ = ppcg_bridge_verify(img, guest, main_); if (0 && r_ < 0)", "hostlib_run.sh", "ppc: patched hash: status"),
 ("the hook takes every number", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "if (hl_nr_in_range(no) && ppcg_bridge_accepts(no)) return", "if (1) return", "hostlib_run.sh", "ppc interpreter: status"),
 ("the guest pointers are not checked against gmem", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "return hl_pin_check(&g_bridge_pin, host, len, acc);", "(void)host; (void)len; (void)acc; return 1;", "hostlib_run.sh", "ppc interpreter: status"),
 ("the bridge is never opened", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "const char *e_ = ppcg_bridge_open(base, size);", "const char *e_ = (const char *)0;", "hostlib_run.sh", "ppc interpreter: status"),
 ("the pins of a call are not released", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "\thl_pin_release(&g_bridge_pin);\n", "", "hostlib_run.sh", "ppc interpreter: status"),
 ("only r3 to r6 are passed to the provider", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "for (int i = 3; i <= 10; i++) f.r[i] = cpu->gpr[i];", "for (int i = 3; i <= 6; i++) f.r[i] = cpu->gpr[i];", "hostlib_run.sh", "mix rc="),
 ("a bridge call changes r13", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "cpu->gpr[3] = f.r[3];\n\tcpu->pc += 4;", "cpu->gpr[3] = f.r[3];\n\tcpu->gpr[13] = 0;\n\tcpu->pc += 4;", "hostlib_run.sh", "regs: r13"),
 ("a bridge call changes CR1", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "cpu->gpr[3] = f.r[3];\n\tcpu->pc += 4;", "cpu->gpr[3] = f.r[3];\n\tcpu->cr &= ~0x0f000000u;\n\tcpu->pc += 4;", "hostlib_run.sh", "regs: cr rc="),
 ("the hook takes 64 KiB above the range", M + "hl_bind.h", "nr >= HL_NR_BASE && nr <= HL_NR_LAST;", "nr >= HL_NR_BASE && nr <= HL_NR_LAST + 0x10000u;", "hostlib_run.sh", "0x44430000 after a verified library"),
 ("the hook ends right after the last function", M + "hl_bind.h", "nr >= HL_NR_BASE && nr <= HL_NR_LAST;", "nr >= HL_NR_BASE && nr <= 0x4442e00du;", "hostlib_run.sh", "unsupported guest syscall 1145233422"),
 ("the bridge checks a guest range for reading only", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "return hl_pin_check(&g_bridge_pin, host, len, acc);", "return hl_pin_check(&g_bridge_pin, host, len, 1);", "hostlib_run.sh", "fault: read-only output"),
 ("a slot past the table answers 0", M + "hl_bind.c", "if (ops) ops->set_result(frame, HL_E_FAULT);", "if (ops) ops->set_result(frame, 0);", "hostlib_run.sh", "fault: slot past the table"),
 ("the gmem check covers only the first byte of a guest range", M + "hl_pin.h", "gmem_check(a, len, (unsigned)acc)", "gmem_check(a, 1, (unsigned)acc)", "hostlib_run.sh", "ppc interpreter: status"),
 ("a range that ends past the window is not refused by hl_g2h (gmem_check also refuses it, so only the unit test sees it)", M + "hl_host.c", "\tif (end > w->size) return NULL;\n", "", "host_legs.sh", "!hl_g2h(sizeof mem, 1, HL_ACC_R)"),
 # numbers are the bridge's only after the library of the table verified
 ("the hook takes the table's numbers before any library verified", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "if (hl_nr_in_range(no) && ppcg_bridge_accepts(no)) return", "if (hl_nr_in_range(no)) return", "hostlib_run.sh", "ppc: raw bridge number: status"),
 ("any table verified counts as this table verified", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "return g_bridge_verified >> k & 1;", "return g_bridge_verified != 0;", "hostlib_run.sh", "0x44421000 after a verified library"),
 ("a number of a library no table is for is taken while nothing is verified", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "\tif (!g_bridge_verified) return 0;\n", "", "hostlib_run.sh", "raw number of no table before any stub"),
 ("a library under the install name without a hash is accepted", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "\tif (own && r == 0) return -2;\n", "", "hostlib_run.sh", "ppc: library without a hash: status"),
 ("the main program is not verified", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "#define PPCG_BRIDGE_VERIFY_MAIN(path, img) PPCG_BRIDGE_VERIFY_AS(path, img, 1)", "#define PPCG_BRIDGE_VERIFY_MAIN(path, img) ((void)0)", "hostlib_run.sh", "ppc: main program with the table's hash: status"),
 ("the table's hash under another install name is accepted", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "\tif (!own && r == -1) {\n\t\tfor (size_t i = 0; i < PPCG_NTABLES; i++)\n\t\t\tif (hl_stub_verify(img, &g_tables[i]) == 1) return -3; /* the hash of a table, under the name of none */\n\t}\n", "", "hostlib_run.sh", "ppc: the table's stub under another name: status"),
 # the hash covers the library name and the base
 ("the hash ignores the slot base", M + "hl_abi_hash.h", "\th = hl_fnv(h, base);\n", "", "host_legs.sh", "hl_stub_verify(&img, &other_base) == -1"),
 ("the hash ignores the library name", M + "hl_abi_hash.h", "\tfor (const char *s = l->name; ; s++) { h = hl_fnv(h, (uint8_t)*s); if (!*s) break; }\n", "", "host_legs.sh", "hl_stub_verify(&img, &other_name) == -1"),
 ("verify takes the base of index 0", M + "hl_bind.c", "hl_abi_hash(t->lib, HL_LIB_BASE(t->index))", "hl_abi_hash(t->lib, HL_NR_BASE)", "host_legs.sh", "hl_stub_verify(&img, &TAB) == 1"),
 # the list of tables (slots, descriptors)
 ("two tables may have one index", M + "hl_bind.c", '\t\tif (t->lib[d->index]) { snprintf(err, en, "%s: index %u is taken by another table", name, d->index); goto fail; }\n', "", "host_legs.sh", 'strstr(err, "taken")'),
 ("library index 16 is accepted", M + "hl_bind.c", "if (d->index >= HL_LIB_COUNT)", "if (d->index > HL_LIB_COUNT)", "host_legs.sh", 'strstr(err, "past the last library")'),
 ("a table with 4097 functions is accepted", M + "hl_bind.c", "if (d->lib->nfuncs > HL_LIB_SLOTS)", "if (d->lib->nfuncs > HL_LIB_SLOTS + 1)", "host_legs.sh", 'strstr(err, "do not fit")'),
 ("the open step is never run", M + "hl_bind.c", "int32_t st = d->open ? d->open(env) : 0;", "int32_t st = 0; (void)env;", "host_legs.sh", "nres == 1"),
 ("the open steps run before the tables are checked", M + "hl_bind.c", "\t\tconst char *name = d->lib->name;\n", "\t\tconst char *name = d->lib->name;\n\t\tif (d->open) (void)d->open(env);\n", "host_legs.sh", "nres == 0"),
 ("the symbols are bound after the open steps", M + "hl_bind.c", "\t\tif (!(t->lib[d->index] = bind_lib(d->lib, abi, err, en))) goto fail;\n\t}\n\tfor (size_t k = 0; k < n; k++) {\n\t\tconst struct hl_table *d = tabs[k];\n\t\tint32_t st = d->open ? d->open(env) : 0;\n\t\tif (st) { snprintf(err, en, \"%s: provider open failed: %d\", d->lib->name, (int)st); goto fail; }\n", "\t\tt->lib[d->index] = calloc(1, sizeof(struct lib)); /* keeps the duplicate-index test */\n\t}\n\tfor (size_t k = 0; k < n; k++) {\n\t\tconst struct hl_table *d = tabs[k];\n\t\tint32_t st = d->open ? d->open(env) : 0;\n\t\tif (st) { snprintf(err, en, \"%s: provider open failed: %d\", d->lib->name, (int)st); goto fail; }\n\t\tif (!(t->lib[d->index] = bind_lib(d->lib, abi, err, en))) goto fail;\n", "host_legs.sh", "strstr(err, \"th_add\") && nres == 0"),
 ("the stubs trap with the first library's numbers", M + "hostlib-stubgen.py", "        nr = base + slot", "        nr = BASE + slot", "host_legs.sh", "does not trap with its library's first number"),
 ("hl_dump gives every library the first base", M + "hl_dump.c", 'printf("base 0x%08x\\n", HL_LIB_BASE(HL_LIB_INDEX))', 'printf("base 0x%08x\\n", HL_NR_BASE)', "host_legs.sh", "the test library (index 14) does not start"),
 ("the checker accepts 4097 functions", T + "/hostlib_gen_check.py", "if len(names) > span:", "if len(names) > span + 1:", "gen_check_test.sh", "4097 functions were accepted"),
 # the m68k_bridge table, through a ppc guest
 ("m68k_bridge: two rows swapped (run and set_address_bits)", "src/startup/mldr/emu/hostlib/gen/m68k_bridge.c", "\t{ 434 /* m68kb_run */, 6, 2, 1 },\n\t{ 444 /* m68kb_set_address_bits */, 7, 3, 1 },\n", "\t{ 434 /* m68kb_run */, 7, 3, 1 },\n\t{ 444 /* m68kb_set_address_bits */, 6, 2, 1 },\n", "hostlib_run.sh", "FAIL: m68k_bridge interpreter"),
 ("m68k_bridge: an out marked as in (create's handle)", "src/startup/mldr/emu/hostlib/gen/m68k_bridge.c", "\t{ 6, EMU_HL_A_OUT, 0 },\n\t{ 2, EMU_HL_A_OUT, 0 },\n", "\t{ 6, EMU_HL_A_IN, 0 },\n\t{ 2, EMU_HL_A_OUT, 0 },\n", "hostlib_run.sh", "FAIL: m68k_bridge interpreter"),
 ("m68k_bridge: one argument fewer (create)", "src/startup/mldr/emu/hostlib/gen/m68k_bridge.c", "{ EMU_HL_FUNCTION, 0, 1, 1, 6,", "{ EMU_HL_FUNCTION, 0, 1, 1, 5,", "hostlib_run.sh", "FAIL: m68k_bridge interpreter"),
 ("m68k_host.sh builds a host without the provider", "tests/mldr/macos/hostlib/m68k_host.sh", 'ppc_build_host "$OUT" "" "-DHL_BRIDGE_M68K" 1', 'ppc_build_host "$OUT" "" "-DHL_BRIDGE_M68K"', "hostlib_run.sh", "(m68k_host.sh host): the command did not build a host"),
 ("m68k_stub.sh writes into its OUTDIR inside classic's folder", "tests/mldr/macos/hostlib/m68k_stub.sh", '"$OUT" "$M68K_BRIDGE_INC" "$M68K_BRIDGE_INC/.." ||', '"$OUT" /nonexistent ||', "hostlib_run.sh", "m68k_stub.sh: OUTDIR inside classic's sources (under the folder)"),
 ("the OUTDIR guard compares the text of the path", "tests/mldr/macos/hostlib/outdir_guard.py", "os.path.samefile(a, d)", "a == d", "hostlib_run.sh", "(another spelling in upper case)"),
 ("m68k_bridge: the table starts at the wrong number", M + "hl_slots.h", "#define HL_LIB_M68K_BRIDGE 1u", "#define HL_LIB_M68K_BRIDGE 2u", "hostlib_run.sh", "m68k_bridge does not start at 0x44421000"),
 ("m68k_bridge: the stubs trap from the first library's numbers", M + "hostlib-stubgen.py", "        nr = base + slot", "        nr = BASE + slot", "hostlib_run.sh", "FAIL: m68k_bridge interpreter"),
 ("m68k_bridge: the out of an error result is not written back", M + "hl_flat.c", "\tint32_t rc = call8(fn, v);\n", "\tint32_t rc = call8(fn, v);\n\tif (rc < 0) return rc;\n", "hostlib_run.sh", "FAIL: m68k_bridge interpreter"),
 # the window the host hands a provider (ppcg_window_check.h)
 ("window: no guard behind it", "tests/mldr/macos/ppcguest/ppcg_bridge.h", "HA_PAGE_SIZE, hl_env_pin", "0, hl_env_pin", "hostlib_run.sh", "guard_after is not a whole number"),
 ("window: a hole inside it", "tests/mldr/macos/ppcguest/ppcg_host.c", '\tif (r < 0) die("gmem_init failed (%ld)", r);\n', '\tif (r < 0) die("gmem_init failed (%ld)", r);\n\tmunmap(g_gs.win + 0x40000000u, HA_PAGE_SIZE);\n', "hostlib_run.sh", "a page of the guest's 4 GiB is not a mapping"),
 ("window: the guard is unmapped", "tests/mldr/macos/ppcguest/ppcg_host.c", '\tif (r < 0) die("gmem_init failed (%ld)", r);\n', '\tif (r < 0) die("gmem_init failed (%ld)", r);\n\tmunmap(g_gs.win + WINDOW_SIZE, HA_PAGE_SIZE);\n', "hostlib_run.sh", "guard behind the window is not a mapping"),
 ("window: the guard is readable", "tests/mldr/macos/ppcguest/ppcg_host.c", '\tif (r < 0) die("gmem_init failed (%ld)", r);\n', '\tif (r < 0) die("gmem_init failed (%ld)", r);\n\tmprotect(g_gs.win + WINDOW_SIZE, HA_PAGE_SIZE, PROT_READ);\n', "hostlib_run.sh", "the guard behind the window is accessible"),
 ("window: pin accepts an unmapped range", M + "hl_pin.h", "\tif (gmem_check(a, len, access) != 0) return -1;\n", "", "hostlib_run.sh", "pin accepted"),
]

def sh(cmd, env, cwd):
    return subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=1800)

def scratch():
    d = tempfile.mkdtemp(prefix="hlprobe.")
    for rel in (MLDR + "/macos", MLDR + "/emu", T, "src/desktop-integration/darlinghost/include", "tests/mldr/macos/winalloc_test.c", "tests/mldr/macos/ppcguest", MLDR + "/loader.h", MLDR + "/fat_slice.c", MLDR + "/fat_slice.h"):
        src, dst = os.path.join(ROOT, rel), os.path.join(d, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.isdir(src):
            shutil.copytree(src, dst, ignore=shutil.ignore_patterns("libcxx", "libcxxabi", "libdispatch", "libsystem", "dyld-port", "machsrv", "*.o"))
        else:
            shutil.copy(src, dst)
    return d

def free_mb():
    st = os.statvfs(tempfile.gettempdir())
    return st.f_bavail * st.f_frsize // (1 << 20)

def main():
    # One copy of the sources for the whole run: a mutant changes one file in it and the file is put back afterwards, so the run
    # writes what one copy takes, not one copy per mutant. Every result is printed at once (flush), so a stopped run still tells
    # what it had found.
    env = dict(os.environ, HOST_LEGS=os.environ.get("HOST_LEGS", "native"))
    only = os.environ.get("ONLY")
    d = scratch()
    survived = 0
    floor = int(os.environ.get("MIN_FREE_MB", "0"))
    last = "none (baseline)"
    try:
        env["SRC_ROOT"] = d
        # a green baseline for every script the rows use (a script that is red by itself would "kill" every row that runs it)
        for script in [only] if only else sorted({m[4] for m in MUT}):
            if script == "hostlib_run.sh": env["CORES"] = os.environ.get("CORES", "interpreter")
            r = sh(["bash", os.path.join(d, T, script)], env, d)
            if r.returncode != 0:
                print("baseline FAILED: %s\n" % script + r.stdout[-3000:], flush=True); return 1
            print("baseline ok: %s" % script, flush=True)
        for name, rel, old, new, script, want in MUT:
            if only and script != only: continue
            if floor and free_mb() < floor:
                print("STOPPED: %d MiB free, below MIN_FREE_MB=%d; last mutant run: %s" % (free_mb(), floor, last), flush=True)
                return 2
            last = name
            p = os.path.join(d, rel)
            orig = open(p, "rb").read()
            s = orig.decode()
            if s.count(old) != 1:
                print("ERROR %s: pattern occurs %d times" % (name, s.count(old)), flush=True); survived += 1; continue
            try:
                open(p, "w").write(s.replace(old, new))
                if script == "hostlib_run.sh": env["CORES"] = os.environ.get("CORES", "interpreter")
                r = sh(["bash", os.path.join(d, T, script)], env, d)
            finally:
                open(p, "wb").write(orig)
            if r.returncode == 0:
                print("SURVIVED %s" % name, flush=True); survived += 1
            elif want not in r.stdout:
                print("ERROR %s: failed, but not at %r\n%s" % (name, want, r.stdout[-1500:]), flush=True); survived += 1
            else:
                print("killed   %s (%s: %s)" % (name, script, want), flush=True)
    finally:
        shutil.rmtree(d, ignore_errors=True)
    print("%d mutants, %d not killed" % (len(MUT), survived), flush=True)
    return 1 if survived else 0

sys.exit(main())
