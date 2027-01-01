#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for the binder: for each check, remove it in a scratch copy of src/startup/mldr/macos and
require binder_run.sh to fail, and (for checks with a crafted input) to fail in the intended test.
Run: python3 -I binder_probes.py [LABEL-SUBSTRING]   Scratch files go to $OUT/probe (default build-macos/tests/probe)."""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MLDR = os.path.join(HERE, "..", "..", "..", "src", "startup", "mldr", "macos")
OUT = os.environ.get("OUT", os.path.join(HERE, "..", "..", "..", "build-macos", "tests"))
SCRATCH = os.path.join(OUT, "probe")

# (file, die call to remove, test that must catch it)
CHECKS = [
    ("macho_map.c", 'macho_die("bad dylib name offset")', "dylib_nameoff"),
    ("macho_map.c", 'macho_die("unterminated dylib name")', "dylib_unterminated"),
    ("binder.c", 'die_kind(kind, "opcode stream truncated in uleb128")', "trunc_uleb"),
    ("binder.c", 'die_kind(kind, "uleb128 overflow")', "uleb_overflow"),
    ("binder.c", 'die_kind("bind", "opcode stream truncated in sleb128")', "trunc_sleb"),
    ("binder.c", 'die_kind(kind, "info outside the mapped file")', "bind_oob"),
    ("binder.c", 'die_kind(kind, "bad segment index")', "seg_index"),
    ("binder.c", 'die_kind(kind, "target segment is not mapped")', "bind_pagezero"),
    ("binder.c", 'die_kind(kind, "target outside segment")', "bind_offset"),
    ("binder.c", 'die_kind(kind, "target segment not writable")', "bind_ro"),
    ("binder.c", 'die_kind(kind, w == 8 ? "target not 8-byte aligned" : "target not 4-byte aligned")', "bind_unaligned"),
    ("binder.c", 'die_kind(kind, "run overflows")', "bind_run_wrap"),
    ("binder.c", 'die_kind("bind", "dylib symbol name unterminated")', "sym_unterminated"),
    ("binder.c", 'die_kind("bind", "sleb128 overflow")', "sleb_overflow"),
    ("macho_map.c", 'macho_die("too many segments in one image")', "max_segs"),
    ("macho_map.c", 'macho_die("too many dylib dependencies")', "max_deps"),
    ("macho_map.c", 'macho_die("load commands exceed header buffer")', "max_cmds"),
    ("macho_map.c", 'macho_die("dylib name too long")', "dylib_name_long"),
    ("macho_map.c", 'macho_die("short LC_DYLD_INFO")', "info_short"),
    ("macho_map.c", 'macho_die("short LC_SYMTAB")', "symtab_short"),
    ("macho_map.c", 'macho_die("short LC_DYSYMTAB")', "dysymtab_short"),
    ("macho_map.c", 'macho_die("short LC_MAIN")', "main_short"),
    ("binder.c", 'die_kind("rebase", "opcode stream ends without DONE")', "rebase_no_done"),
    ("binder.c", 'die_kind("rebase", "bad opcode")', "rebase_badop"),
    ("binder.c", 'die_kind("rebase", "type is not pointer")', "rebase_type"),
    ("binder.c", 'die_kind("bind", "opcode stream ends without DONE")', "no_done"),
    ("binder.c", 'die_kind("bind", "opcode stream truncated in symbol name")', "trunc_symbol"),
    ("binder.c", 'die_kind("bind", "special dylib ordinal unsupported")', "special_ordinal"),
    ("binder.c", 'die_kind("bind", "threaded binds unsupported")', "threaded"),
    ("binder.c", 'die_kind("bind", "bad opcode")', "bad_opcode"),
    ("binder.c", 'die_kind("bind", "no symbol set")', "no_symbol"),
    ("binder.c", 'die_kind("bind", "type is not pointer")', "bad_type"),
    ("binder.c", 'die_kind("bind", "dylib ordinal out of range")', "ordinal_range"),
    ("binder.c", 'die_kind("bind", "ordinal names a dylib that is not loaded")', "ordinal_unloaded"),
    ("binder.c", 'die_kind("bind", "symbol not found")', "symbol_missing"),
    ("binder.c", 'die_kind("bind", "weak binds unsupported")', "weak"),
    ("binder.c", 'die_kind("bind", "lazy binds unsupported (link with -bind_at_load)")', "lazy"),
    ("binder.c", 'die_kind("fixups", "chained fixups unsupported (link with -no_fixup_chains)")', "chained"),
    ("binder.c", 'die_kind("bind", "dylib symbol table bad extdef range")', "sym_extdef"),
    ("binder.c", 'die_kind("bind", "dylib symbol table outside the mapped file")', "sym_stroff"),
    ("binder.c", 'die_kind("bind", "dylib symbol name outside string table")', "sym_strx"),
]
# (file, exact text, replacement): behaviour changes that must break some test
BEHAVIOUR = [
    ("macho_map.c", "i >= MACHO_NAME_MAX", "i >= MACHO_NAME_MAX - 1"),
    ("macho_map.c", "img->ndeps == MACHO_MAX_DEPS", "img->ndeps == MACHO_MAX_DEPS - 1"),
    ("macho_map.c", "mh.sizeofcmds > (uint64_t)got - hsize", "mh.sizeofcmds >= (uint64_t)got - hsize"),
    ("binder.c", "rd_n(img, where, 8) + img->slide", "rd_n(img, where, 8)"),
    ("binder.c", "wr_n(img, where, v, psize(img));", "wr_n(img, where, rd_n(img, where, psize(img)), psize(img));"),
    ("binder.c", "v += (uint64_t)addend;", ""),
    ("binder.c", "(s->flags & SG_READ_ONLY)", "0"),
    ("binder.c", "(long)len, s->prot & ~PROT_WRITE", "(long)len, s->prot"),
    ("binder.c", "img->deps[ord - 1]", "img->deps[ord]"),
    ("binder.c", "libs[i]->id[0] && ", ""),
    ("binder.c", "ord > img->ndeps)", "ord > img->ndeps + 1)"),
    ("binder.c", "(b & 0x7e)", "(b & 0x7f)"),
    ("binder.c", "if (shift > 63 ||", "if (shift > 70 ||"),
    ("binder.c", "shift < 64 && (b & 0x40)", "0"),
    ("binder.c", "if (shift > 63) die_kind", "if (shift > 70) die_kind"),
    ("binder.c", "(off & (w - 1))", "(off & 3)"),
    ("binder.c", "s->vmsize - off < w", "s->vmsize - off <= w"),
    ("binder.c", "s->vmsize - off < w", "s->vmsize - off < w - 4"),
    ("binder.c", "(b & 0x7e)", "(b & 0x7c)"),
    ("binder.c", "off > s->vmsize ||", "0 ||"),
    ("binder.c", "if (n) slot(", "if (1) slot("),
    ("binder.c", 'if (__builtin_add_overflow(skip, psize(img), &step)) die_kind(kind, "stride overflows");', "__builtin_add_overflow(skip, psize(img), &step);"),
    ("binder.c", "n > 1 && n - 1 >", "n - 1 >"),
    ("binder.c", "case 0x30: off += uleb(&p, end, \"rebase\"); continue;", "case 0x30: off = uleb(&p, end, \"rebase\"); continue;"),
    ("binder.c", "case 0x40: off += (uint64_t)imm * psize(img);", "case 0x40: off += (uint64_t)imm * 16;"),
    ("binder.c", "case 0x50: n = imm; break;", "case 0x50: n = imm + 1; break;"),
    ("binder.c", "case 0x60: n = uleb(&p, end, \"rebase\"); break;", "case 0x60: n = 1; uleb(&p, end, \"rebase\"); break;"),
    ("binder.c", "case 0x70: skip = uleb(&p, end, \"rebase\"); break;", "case 0x70: uleb(&p, end, \"rebase\"); break;"),
    ("binder.c", "case 0x80: n = uleb(&p, end, \"rebase\"); skip = uleb(&p, end, \"rebase\"); break;",
     "case 0x80: skip = uleb(&p, end, \"rebase\"); n = uleb(&p, end, \"rebase\"); break;"),
    ("binder.c", "case 0x20: seg = imm; off = uleb(&p, end, \"rebase\"); continue;", "case 0x20: seg = 1; off = uleb(&p, end, \"rebase\"); continue;"),
    ("binder.c", "case 0x20: ord = (int64_t)uleb(&p, end, \"bind\"); continue;", "case 0x20: ord = (int64_t)uleb(&p, end, \"bind\") + 1; continue;"),
    ("binder.c", "case 0x80: off += uleb(&p, end, \"bind\"); continue;", "case 0x80: off += 8 + uleb(&p, end, \"bind\"); continue;"),
    ("binder.c", "case 0xa0: skip = uleb(&p, end, \"bind\"); break;", "case 0xa0: uleb(&p, end, \"bind\"); break;"),
    ("binder.c", "case 0xb0: skip = (uint64_t)imm * psize(img); break;", "case 0xb0: skip = (uint64_t)imm * 4; break;"),
    ("binder.c", "case 0xc0: n = uleb(&p, end, \"bind\"); skip = uleb(&p, end, \"bind\"); break;",
     "case 0xc0: skip = uleb(&p, end, \"bind\"); n = uleb(&p, end, \"bind\"); break;"),
    ("binder.c", "case 0x60: addend = sleb(&p, end); continue;", "case 0x60: sleb(&p, end); continue;"),
    ("binder.c", "case 0x70: seg = imm; off = uleb(&p, end, \"bind\"); continue;", "case 0x70: seg = 2; off = uleb(&p, end, \"bind\"); continue;"),
    ("binder.c", "case 0x30: if (imm)", "case 0x30: if (!imm)"),
    ("binder.c", "(N_TYPE | N_EXT)) != (N_SECT | N_EXT)", "N_EXT) != N_EXT"),
    ("binder.c", "(N_TYPE | N_EXT)) != (N_SECT | N_EXT)", "N_TYPE) != N_SECT"),
    ("binder.c", "return rd_n(lib, nl + 8, psize(lib)) + lib->slide;", "return rd_n(lib, nl + 8, psize(lib));"),
    ("binder.c", "lib->iextdefsym + lib->nextdefsym > lib->nsyms)", "lib->iextdefsym + lib->nextdefsym >= lib->nsyms)"),
    ("macho_map.c", "entry = img->segs[i].vmaddr + main_off;", "entry = img->segs[i].vmaddr;"),
    ("macho_map.c", "img->segs[i].fileoff == 0 && img->segs[i].filesize", "img->segs[i].fileoff == 0"),
    ("macho_map.c", "s.vmaddr += img->slide;", ""),
    ("macho_map.c", "f32(p + 16 + 4 * arch->pc_index)) + img->slide", "f32(p + 16 + 4 * arch->pc_index))"),
    ("macho_map.c", "rec->vmaddr = s.vmaddr + img->slide;", "rec->vmaddr = s.vmaddr;"),
    ("macho_map.c", "img->weak_bind_size = f32(p + 28)", "img->weak_bind_size = f32(p + 24)"),
    ("macho_map.c", "img->lazy_bind_size = f32(p + 36)", "img->lazy_bind_size = f32(p + 32)"),
    ("macho_map.c", "img->symoff = f32(p + 8)", "img->symoff = f32(p + 12)"),
    ("macho_map.c", "img->iextdefsym = f32(p + 16)", "img->iextdefsym = f32(p + 20)"),
    ("macho_map.c", "off < 24 ||", "off < 4 ||"),
    ("macho_map.c", "off >= s->fileoff && off - s->fileoff <= s->filesize && size <= s->filesize", "off >= s->fileoff && off - s->fileoff <= s->filesize && size < s->filesize"),
    ("macho_map.c", "+ 0x3fffffffull) & ~0x3fffffffull", "+ 0) & ~0x3fffffffull"),
]


def remove_check(text, call):
    """Replace `if (cond) CALL;` (or a bare `CALL;`) with an empty statement."""
    pat = r"if \([^;{}]*?\)\s*" + re.escape(call) + ";"
    new, n = re.subn(pat, ";", text)
    if n == 0:
        new, n = re.subn(re.escape(call) + ";", ";", text)
    if n != 1:
        raise SystemExit("probe site not found exactly once: " + call)
    return new


def run(probe_dir, expect):
    env = dict(os.environ, BINDER_WERROR="", MACHO_MAP_DIR=probe_dir, OUT=os.path.join(SCRATCH, "out"))
    r = subprocess.run(["bash", os.path.join(HERE, "binder_run.sh")], env=env, capture_output=True, text=True)
    out = r.stdout + r.stderr
    if r.returncode == 0 or "binder OK" in out:
        return "SURVIVED (tests still pass)"
    if re.search(r"\d: (fatal )?error:", out):  # a compiler error, not a crashed guest
        return "BROKEN BUILD (not a test failure)"
    if expect and ("FAIL: crafted %s " % expect) not in out:
        return "failed, but not in crafted %s: %s" % (expect, out.strip().splitlines()[-1])
    return None


def main():
    probe_dir = os.path.join(SCRATCH, "mldr")
    os.makedirs(probe_dir, exist_ok=True)
    bad = 0
    jobs = [(f, lambda t, c=c: remove_check(t, c), k, c) for f, c, k in CHECKS]
    for f, old, new in BEHAVIOUR:
        def mutate(t, old=old, new=new):
            if t.count(old) != 1:
                raise SystemExit("probe site not found exactly once: " + old)
            return t.replace(old, new)
        jobs.append((f, mutate, "", old))
    for f, mutate, expect, label in jobs:
        if sys.argv[1:] and sys.argv[1] not in label:
            continue
        for name in [n for n in os.listdir(MLDR) if os.path.isfile(os.path.join(MLDR, n))]:
            shutil.copy2(os.path.join(MLDR, name), os.path.join(probe_dir, name))
        shutil.copytree(os.path.join(MLDR, "host"), os.path.join(probe_dir, "host"), dirs_exist_ok=True)  # seam headers
        path = os.path.join(probe_dir, f)
        text = open(path).read()
        open(path, "w").write(mutate(text))
        verdict = run(probe_dir, expect)
        print(("KILLED   " if verdict is None else "PROBLEM  ") + label + ("" if verdict is None else "  -> " + verdict))
        bad += verdict is not None
    print("%d probes, %d problems" % (len(jobs), bad))
    sys.exit(1 if bad else 0)


main()
