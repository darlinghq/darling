#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for argv_test.sh, run.sh, libsys.sh, multidylib.sh and bundle.sh: each edits a scratch copy of dmac, rebuilds it, and its script must then fail.
A probe that runs a real engine names the row that must fail; any other failure, or a row that already fails
without the mutation, is a probe error, not a kill. It needs that row's engine
and guest, otherwise it prints SKIP and is not counted. Usage: probes.py SCRATCH_DIR (python3 -I)"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
SRC = os.path.join(REPO, "src/startup/mldr/macos/dmac")
ENG = os.environ.get("ENGINES") or os.path.join(REPO, "build-macos")
scratch = sys.argv[1]

def files(var, default, *names):
    """NAMES under $VAR, or under DEFAULT in the engines dir, as the test scripts resolve them."""
    return tuple(os.path.join(os.environ.get(var) or os.path.join(ENG, default), n) for n in names)

FEX, PPC = files("", "fex", "fex_host"), files("", "ppc", "build/ppcg_host")
LAUNCH = files("", "dyld/out/test", "launch", "dyld")
X86 = files("X86", "x86guest", "g/hello", "g/bsd", "lib/libSystem.B.dylib")
# what a real-engine probe needs: arch, start of the FAIL line of the row it must break, files
RUN_PPC, RUN_X86 = ("ppc", "ppc hello ", PPC), ("x86_64", "x86_64 hello ", FEX)
RUN_ARM64 = ("arm64", "arm64 exit3 ", LAUNCH + files("", "dyld/out/test", "hello"))
LIBSYS_X86, LIBSYS_EXIT = ("x86_64", "x86_64.hello:", FEX + X86), ("x86_64", "x86_64.exit7:", FEX + X86)
LIBSYS_ARM64 = ("arm64", "arm64.libc_misc:", LAUNCH + files("ARM64_LIBC", "dyld/out/libc", "root/app/libc_misc", "ref/libc_misc"))
MULTI_X86 = ("x86_64", "x86_64.three:", FEX + files("X86_MULTI", "x86_64_multidylib", "g/three64", "g/multidylib_ref", "lib/libSystem.B.dylib"))
VCHROOT = ("arm64", "arm64.vchroot:", LAUNCH + files("M6", "tests/mach_m6", "t_on.out", "root/app/m6_guest"))

def NAMED(row):
    """A probe with no engine whose kill is the argv_test.sh row ROW; nothing to look for on disk."""
    return ("ppc", row + " ", ())

PROBES = [
    # name, what it needs (None: no engine), mutation (old, new), test script it must break[, source file, default dmac.c]
    ("ppc sent to fex_host", RUN_PPC, ("if (guest == DMAC_PPC) return native == DMAC_ARM64 ?", "if (guest == DMAC_PPC) return native ? &fex32 : native == DMAC_ARM64 ?"), "run.sh", "dmac_pick.c"),
    ("engine status 3 mapped to 0", RUN_ARM64,
     ("execv(l->path, l->av);", "if (fork() == 0) execv(l->path, l->av);\n\tint w; wait(&w); return WEXITSTATUS(w) == 3 ? 0 : WEXITSTATUS(w);"), "run.sh"),
    ("i386 and x86_64 modes swapped", RUN_X86, ('NULL, "x86_64", fex_build }, fex32 = { fex, NULL, "i386",', 'NULL, "i386", fex_build }, fex32 = { fex, NULL, "x86_64",'), "run.sh", "dmac_pick.c"),
    ("x86 guests refused on an arm64 host", RUN_X86, ("native == DMAC_ARM64 && guest == DMAC_X86_64", "0"), "run.sh", "dmac_pick.c"),
    ("--libsystem not forwarded", LIBSYS_X86, ('if (libsys) { av[n++] = "--libsystem";', 'if (0) { av[n++] = "--libsystem";'), "libsys.sh"),
    ("--root not forwarded", LIBSYS_ARM64, ('if (root) { av[n++] = "--root";', 'if (0) { av[n++] = "--root";'), "libsys.sh"),
    ("--dylib not forwarded", None, ("k < ndylib;", "k < 0;"), "argv_test.sh"),
    ("--dylib order reversed", None, ("(char *)dylibs[k];", "(char *)dylibs[ndylib - 1 - k];"), "argv_test.sh"),
    ("only the last --dylib kept", None, ("dst = &dylibs[ndylib++];", "dst = &dylibs[0], ndylib = 1;"), "argv_test.sh"),
    ("--dylib accepted for a native guest", None, ("(libsys || alarm || ndylib)", "(libsys || alarm)"), "argv_test.sh"),
    ("--vchroot not forwarded", None, ('if (vchroot) av[n++]', 'if (0) av[n++]'), "argv_test.sh"),
    ("--vchroot accepted without --root", None, ("if (vchroot && !root && !prefix)", "if (0)"), "argv_test.sh"),
    ("an emulated application starts with --root alone", NAMED("emulated application with --root alone"), ("!print && !vchroot && !no_vchroot", "!print && !root && !no_vchroot"), "argv_test.sh"),
    ("an emulated application refused with --vchroot", NAMED("--root and --vchroot start an emulated application"), ("!print && !vchroot && !no_vchroot", "!print && !no_vchroot"), "argv_test.sh"),
    ("--vchroot kept from an emulated guest", NAMED("--root and --vchroot on a ppc guest"), ("if (vchroot) av[n++]", "if (vchroot && native) av[n++]"), "argv_test.sh"),
    ("real x86_64 run without its --dylib", MULTI_X86, ("k < ndylib;", "k < 0;"), "multidylib.sh"),
    ("real arm64 run without --vchroot", VCHROOT, ('if (vchroot) av[n++]', 'if (0) av[n++]'), "multidylib.sh"),
    ("any engine status mapped to 0", LIBSYS_EXIT,
     ("execv(l->path, l->av);", "if (fork() == 0) execv(l->path, l->av);\n\tint w; wait(&w); return 0;"), "libsys.sh"),
    # no real engine: NAMED is the argv_test.sh row that must fail, so that a probe is not killed by an unrelated row (such as "engine not found")
    ("host tool checked against the wrong arch", NAMED("launch of the other arch"), ('engine_file("engine", path, DMAC_NATIVE, 0, e)', 'engine_file("engine", path, DMAC_PPC, 0, e)'), "argv_test.sh"),
    ("guest dyld checked against the wrong arch", NAMED("dyld of the other arch"), ('engine_file("dyld", dyld, c.arch, 1, e)', 'engine_file("dyld", dyld, DMAC_PPC, 1, e)'), "argv_test.sh"),
    ("a dyld that is not Mach-O accepted", NAMED("dyld empty"), ('engine_file("dyld", dyld, c.arch, 1, e)', 'engine_file("dyld", dyld, c.arch, 0, e)'), "argv_test.sh"),
    ("engine slices not looked at", NAMED("dyld of the other arch"), ("rows[i].arch, rows[i].arch, &t);", "rows[i].arch, rows[i].arch, &t); rc = rc && rows[i].arch != want ? rc : 0;"), "argv_test.sh", "dmac_pick.c"),
    ("a defective row hides its reason", NAMED("dyld fat whose row for this host is defective keeps the reason"), ("else if (rc == E_MALFORMED && rows[i].arch == want)", "else if (0)"), "argv_test.sh", "dmac_pick.c"),
    ("any non-Mach-O host tool accepted", NAMED("launch empty"), ('if (!macho_only && len >= 2 && memcmp(hdr, "#!", 2) == 0) return 0;', "if (!macho_only) return 0;"), "argv_test.sh", "dmac_pick.c"),
    ("an unreadable host tool refused", NAMED("launch that may be executed but not read is left to execv"), ("return macho_only ? die(E_NO_ENGINE, \"%s: %s\", w, strerror(errno)) : 0;", "return die(E_NO_ENGINE, \"%s: %s\", w, strerror(errno));"), "argv_test.sh"),
    ("engine files opened blocking", NAMED("dyld a FIFO does not hang dmac"), ("O_RDONLY | O_NONBLOCK", "O_RDONLY"), "argv_test.sh"),
    ("--dylib without '=' accepted", None, ("if (!eq) snprintf", "if (0) snprintf"), "argv_test.sh"),
    ("--dylib empty guest path accepted", None, ("else if (glen == 0)", "else if (0)"), "argv_test.sh"),
    ("--dylib guest path limit off by one", None, ("glen >= MACHO_NAME_MAX", "glen > MACHO_NAME_MAX"), "argv_test.sh"),
    ("--dylib relative guest path accepted", None, ("else if (s[0] != '/')", "else if (0)"), "argv_test.sh"),
    ("--dylib empty host path accepted", None, ("else if (!eq[1])", "else if (0)"), "argv_test.sh"),
    ("duplicate --dylib guest path accepted", None, ("memcmp(spec[j], s, glen) == 0", "0"), "argv_test.sh"),
    ("--dylib for the --libsystem path accepted", None, ("else if (libsys && glen == strlen(LIBSYSTEM_GUEST)", "else if (0 && glen == strlen(LIBSYSTEM_GUEST)"), "argv_test.sh"),
    ("9 --dylib accepted", None, ("#define DMAC_DYLIB_MAX 8", "#define DMAC_DYLIB_MAX 9"), "argv_test.sh"),
    ("--libsystem not counted among the mappings", None, ("(libsys ? 1 : 0) + k + 1 >", "k + 1 >"), "argv_test.sh"),
    ("--print-engine skips the --dylib check", None, ("if (!native && bad_dylibs(", "if (!native && !print && bad_dylibs("), "argv_test.sh"),
    ("empty --libsystem accepted", NAMED("--libsystem with an empty host path"), ("if (libsys && !*libsys)", "if (0)"), "argv_test.sh"),
    ("'..' accepted as the executable name", None, ('strcmp(name, "..") == 0', '0'), "bundle.sh", "dmac_bundle.c"),
    ("bundle containment not checked", None, ("return strncmp(p, dir, n) == 0 && p[n] == '/';", "return n || p;"), "bundle.sh", "dmac_bundle.c"),
    ("bundle prefix compared without the '/'", None, ("p[n] == '/'", "1"), "bundle.sh", "dmac_bundle.c"),
    ("NUL bytes accepted", None, ("if (memchr(xml, 0, n))", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("close tags not matched", None, ("if (o->n != t.n || memcmp(o->s, t.s, t.n) != 0)", "if (!o)"), "bundle.sh", "dmac_bundle.c"),
    ("nested dicts not skipped", None, ("\twhile (depth) {", "\twhile (0) {"), "bundle.sh", "dmac_bundle.c"),
    ("bplist offset size above 8 accepted", None, ("g.osz > 8", "0"), "bundle.sh", "dmac_bundle.c"),
    ("bplist reference size above 8 accepted", None, ("g.rsz > 8", "0"), "bundle.sh", "dmac_bundle.c"),
    ("bplist offset table outside the file accepted", None, ("g.tab < 8 || g.tab > n - 32", "0"), "bundle.sh", "dmac_bundle.c"),
    ("bplist object count not checked against the table", None, ("if (g.nobj == 0 || g.nobj > (n - 32 - g.tab) / (uint64_t)g.osz)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist top object not range checked (message only: bp_obj checks it too)", None, ("if (top >= g.nobj)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist reference not range checked", None, ("if (idx >= g->nobj)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist object offset not range checked", None, ("if (off < 8 || off >= g->tab)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist extended count width not checked", None, ("c >> 4 != 1 || (c & 15) > 3", "0"), "bundle.sh", "dmac_bundle.c"),
    ("bplist string length not checked", None, ("*cnt > (uint64_t)(g->b + g->tab - *data) / (uint64_t)*unit", "0"), "bundle.sh", "dmac_bundle.c"),
    ("bplist dict size not checked", None, ("if (cnt > (uint64_t)(b + g.tab - d) / (2 * (uint64_t)g.rsz))", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist repeated key accepted", None, ("if (found) FAIL(\"CFBundleExecutable appears twice\");", "if (0) FAIL(\"\");"), "bundle.sh", "dmac_bundle.c"),
    ("bplist non-dict root accepted", None, ("if (type != 13)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist non-string key ignored", None, ("if (r) FAIL(\"a key in", "if (0) FAIL(\"a key in"), "bundle.sh", "dmac_bundle.c"),
    ("bplist non-string value accepted", None, ("if (r) FAIL(\"CFBundleExecutable is not a string\");", "if (0) FAIL(\"\");"), "bundle.sh", "dmac_bundle.c"),
    ("bplist lone high surrogate accepted", None, ("if (d < 0xdc00 || d > 0xdfff)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist lone low surrogate accepted", None, ("if (c >= 0xdc00 && c <= 0xdfff) {", "if (0) {"), "bundle.sh", "dmac_bundle.c"),
    ("bplist NUL in the name accepted", None, ("if (c == 0) {", "if (0) {"), "bundle.sh", "dmac_bundle.c"),
    ("bplist overlong name truncated silently", None, ("if (len + k >= outsz) return -2;", "if (len + k >= outsz) break;"), "bundle.sh", "dmac_bundle.c"),
    ("bplist ASCII byte above 0x7f accepted", None, ("if (s[i] >= 0x80)", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("bplist other versions accepted (message only: the reader checks the magic too)", None, ("memcmp(xml, \"bplist00\", 8) != 0", "0"), "bundle.sh", "dmac_bundle.c"),
    ("C1 control byte of a name shown raw", None, ("d <= 0x9F", "d <= 0x8F"), "bundle.sh", "dmac_bundle.c"),
    ("C0 control byte of a name shown raw", None, ("c < 0x20 || c == 0x7F ? '?' : s[0]", "s[0]"), "bundle.sh", "dmac_bundle.c"),
    # dmac run --prefix (prefix_start.sh): each row named must fail
    ("prefix: launchd names not scrubbed", NAMED("env scrub plain:"),
     (["struct launch { const char *path; char **av; };", "struct pfx_ops ops = {", "execv(l->path, l->av);"],
      ["struct launch { const char *path; char **av; };\nstatic char **g_snap;\nstatic void snap(void) { extern char **environ; int n = 0; while (environ[n]) n++; g_snap = malloc((size_t)(n + 1) * sizeof *g_snap); memcpy(g_snap, environ, (size_t)(n + 1) * sizeof *g_snap); }",
       "snap(); struct pfx_ops ops = {", "execve(l->path, l->av, g_snap);"]), "prefix_start.sh"),
    ("prefix: engine gets main's envp, not environ", NAMED("env moved by setenv in dmac:"),
     (["int main(int argc, char **argv)\n{", "execv(l->path, l->av);"],
      ["char **g_envp;\nint main(int argc, char **argv, char **envp)\n{\n\tg_envp = envp;", "{ extern char **g_envp; execve(l->path, l->av, g_envp); }"]), "prefix_start.sh"),
    ("prefix: prepared before the engine check", NAMED("a refused start leaves the prefix empty"),
     (["struct launch { const char *path; char **av; };", "\tif ((rc = engine_file(\"engine\", path, DMAC_NATIVE, 0, e))) return rc;"],
      ["struct launch { const char *path; char **av; };\nstatic int noop(void *c) { (void)c; return 0; }",
       "\tif (prefix) { struct launch q = { path, av }; struct pfx_ops o = { pfx_read_host_account, noop, &q }; pfx_prepare(root, &o); }\n\tif ((rc = engine_file(\"engine\", path, DMAC_NATIVE, 0, e))) return rc;"]), "prefix_start.sh"),
    ("prefix: --root prepares too", NAMED("plain --root leaves an empty folder empty"), ("if (!prefix) return handoff(&l);", "if (!root) return handoff(&l);"), "prefix_start.sh"),
    ("prefix: home compared as text, not by identity", NAMED("prefix HOME named the usual way, HOME spelled through the firmlink"),
     (["static int is_or_holds(", "if (stat(real, &st) != 0 || !S_ISDIR(st.st_mode))", "(st.st_dev == dir->st_dev && st.st_ino == dir->st_ino)"],
      ["static const char *g_dirtext;\nstatic int is_or_holds(", "g_dirtext = real; if (stat(real, &st) != 0 || !S_ISDIR(st.st_mode))", "(dir && strcmp(p, g_dirtext) == 0)"]), "prefix_start.sh"),
    ("prefix: / accepted", NAMED("prefix /"), ('if (st.st_dev == dir->st_dev && st.st_ino == dir->st_ino) return 1;', 'if (strcmp(p, "/") != 0 && st.st_dev == dir->st_dev && st.st_ino == dir->st_ino) return 1;'), "prefix_start.sh"),
    ("prefix: the parent of the home folder accepted", NAMED("prefix the parent of HOME"), ('if (strcmp(p, "/") == 0) return 0;', 'return 0;'), "prefix_start.sh"),
    ("prefix: the second name of the home folder not walked", NAMED("prefix the Data volume"), ("if ((r = is_or_holds(dir, bare)) < 0) return snprintf(", "if (1) return 0;\n\tif ((r = is_or_holds(dir, bare)) < 0) return snprintf("), "prefix_start.sh"),
    ("prefix: the folders above are taken with dot dot", NAMED("prefix the Data volume"),
     ("\t\tchar *slash = strrchr(p, '/');\n\t\tif (slash == p) p[1] = '\\0';\n\t\telse *slash = '\\0';", "\t\tif (strlen(p) > 1000) return 0;\n\t\tstrlcat(p, \"/..\", sizeof p);"), "prefix_start.sh"),
    ("prefix: different --prefix and --root accepted", NAMED("--prefix and another --root"), ("strcmp(other, real) != 0", "0"), "prefix_start.sh"),
    ("prefix: a home folder that cannot be resolved is no home", NAMED("HOME that cannot be resolved"), ("if (e == ENOENT || e == ENOTDIR) {", "if (1) return 0;\n\t\tif (e == ENOENT) {"), "prefix_start.sh"),
    ("prefix: a home folder that opens but has no path counts as missing", NAMED("a HOME given by its /.vol name is not taken for no home"), ("if (stat(home, &hs) != 0) {", "if (1) { (void)hs; errno = ENOENT;"), "prefix_start.sh"),
    ("prefix: a HOME whose stat fails for another reason than absence is no home", NAMED("a HOME given by its /.vol name below a closed folder is refused"),
     ("if (errno == ENOENT || errno == ENOTDIR) return 0;\n\t\t\t\treturn snprintf(why, sz, \"cannot resolve the home folder %s: %s\", home, strerror(errno)), -1;", "return 0;"), "prefix_start.sh"),
    ("prefix: a direct child of /Users compared by the text of its parent", NAMED("no account is known: a direct child of /Users under its second name is refused"),
     ("return parent.st_dev == users.st_dev && parent.st_ino == users.st_ino;", "return strcmp(up, \"/Users\") == 0;"), "prefix_start.sh"),
    ("prefix: the name of a relative home folder is not walked", NAMED("the folder that holds a relative HOME that is a link"), ("if (home[0] == '/') snprintf(abs, sizeof abs, \"%s\", home);", "if (1) snprintf(abs, sizeof abs, \"%s\", real);"), "prefix_start.sh"),
    ("prefix: the account lookup is not retried after ERANGE", NAMED("the account lookup is retried after ERANGE, its home is refused"), ("n <= (size_t)1 << 20; n *= 4", "n <= 4096; n *= 4"), "prefix_start.sh"),
    ("prefix: an incomplete prefix goes on without an account", NAMED("the lookup fails and the prefix lacks a file: refused"), ("if (missing) return snprintf(", "if (0) return snprintf("), "prefix_start.sh"),
    ("prefix: a lookup that fails with EPERM counts as a known account", NAMED("the lookup fails with EPERM and the prefix lacks a file: refused"), ("if (known != 0) {", "if (known != 0 && known != 1) {"), "prefix_start.sh"),
    ("prefix: a complete prefix is refused without an account", NAMED("the lookup fails and the prefix is complete: it starts"), ("const char *missing = pfx_missing_account_file(real);", 'const char *missing = "group";'), "prefix_start.sh"),
    ("prefix: an effective uid of 0 not refused", NAMED("an effective uid of 0 refuses --prefix"), ("if (getuid() == 0 || geteuid() == 0) return snprintf(", "if (getuid() == 0) return snprintf("), "prefix_start.sh"),
    ("prefix: / is not refused without an account", NAMED("no account is known: / is refused"), ('"/Users", home, known == 0 ? acct : NULL', 'NULL, home, known == 0 ? acct : NULL'), "prefix_start.sh"),
    ("prefix: no account and no HOME that exists goes on", NAMED("no account is known and HOME is empty"), ("if (!home || !*home || !realpath(home, hr))", "if ((void)hr, 0)"), "prefix_start.sh"),
    ("prefix: no account and a folder directly inside /Users goes on", NAMED("no account is known: a folder directly inside /Users is refused"), ("if ((r = child_of_users(real)) != 0)", "if ((void)child_of_users, 0)"), "prefix_start.sh"),
    ("prefix: the name of a linked home folder as given is not walked", NAMED("the folder that holds a HOME that is a link"), ("if (strcmp(abs, real) != 0 && (r = is_or_holds(dir, abs)) != 0)", "if (0)"), "prefix_start.sh"),
    ("prefix: a real uid of 0 is not refused", NAMED("a real uid of 0 refuses --prefix"), ("if (getuid() == 0 || geteuid() == 0)", "if (geteuid() == 0)"), "prefix_start.sh"),
    ("prefix: a home folder that cannot be opened is no home", NAMED("a HOME that cannot be opened"), ('if (fd < 0) return snprintf(why, sz, "cannot open the home folder %s: %s", real, strerror(errno)), -1;', "if (fd < 0) return 0;"), "prefix_start.sh"),
    ("prefix: a folder above home that cannot be examined ends the walk", NAMED("a folder above home that cannot be examined"), ("if (stat(p, &st) != 0) return -1;", "if (stat(p, &st) != 0) return 0;"), "prefix_start.sh"),
    ("prefix: pfx_prepare gets the name as given", NAMED("pfx_prepare gets the resolved folder, not the link"), ("pfx_prepare(root, &ops)", "pfx_prepare(prefix, &ops)"), "prefix_start.sh"),
    ("prefix: --print-engine skips the prefix check", NAMED("--print-engine with the home folder is refused too"), ("if (prefix && check_prefix(prefix, root, prefix_dir, why, sizeof why))", "if (prefix && !print && check_prefix(prefix, root, prefix_dir, why, sizeof why))"), "prefix_start.sh"),
    ("prefix: a relative home folder of the account is taken", NAMED("the entry has a relative home folder and the prefix lacks a file: refused"), ("res->pw_dir[0] != '/'", "0"), "prefix_start.sh"),
    ("prefix: a home folder of the account that does not fit is cut", NAMED("the entry has a home folder that does not fit and the prefix lacks a file: refused"), ("else if (snprintf(home, sz, \"%s\", res->pw_dir) >= (int)sz) rc = ENAMETOOLONG;", "else snprintf(home, sz, \"%s\", res->pw_dir);"), "prefix_start.sh"),
    ("bplist shorter than header and trailer accepted", None, ("n < 8 + 32 ||", ""), "bundle.sh", "dmac_bundle.c"),
]
# a probe that cannot run here SKIPs, or FAILs when REQUIRE names its arch
REQ = set(a for a in os.environ.get("REQUIRE", "").split(",") if a)
HOST = subprocess.run(["/bin/bash", "-c", '. "$1"; echo "$HOST_ARCH"', "-", os.path.join(REPO, "src/startup/mldr/macos/host/host_arch.sh")],
                      capture_output=True, text=True, check=True).stdout.strip()
# the test scripts must not fail on a skip of their own, nor run another selection of rows
ENV = {k: v for k, v in os.environ.items() if k not in ("REQUIRE", "D_ONLY", "DMAC_TEST_CASE", "PPC_CORES")}

# a run hit the test's own alarm (142) or the engine's: a slow machine, not the mutation
TIMEOUT = re.compile(r"(status |exited |rc=)142|ran too long")

def missing(need):
    """Why a probe that needs NEED cannot run, or ""."""
    arch, _, paths = need
    if HOST == "x86_64" and arch != "ppc": # no FEX there, and no x86_64 guest dyld for the launcher yet
        return "no %s guest runs on an %s host" % (arch, HOST)
    if need is VCHROOT and os.geteuid() == 0: # without --vchroot its unlink and rename calls name real host paths
        return "not run as root"
    return next(("%s is not built" % p for p in paths if not os.path.exists(p)), "")

def tail(out):
    return " / ".join(out.splitlines()[-2:])

def baseline_error(script, need, rc, out):
    """Why the row does not pass without a mutation, or "". run.sh has no row filter, so only its ok line counts."""
    row = need[1][:-1] if need else ""
    if (rc == 0 or script == "run.sh") and (not row or any(l == "ok: " + row or l.startswith("ok: " + row + (" " if row.endswith(":") else " (")) for l in out.splitlines())):
        return ""
    return "%s %s fails without the mutation: status %d (%s)" % (script, need[1][:-1] if need else "", rc, tail(out))

def verdict(name, need, rc, out):
    """(failed, line) for a test script that exited RC with stdout OUT under the mutation."""
    if rc == 0:
        return True, "PROBE SURVIVED: %s" % name
    want = "FAIL: " + need[1] if need else "FAIL"
    fail = next((l for l in out.splitlines() if l.startswith(want)), "")
    if not fail or TIMEOUT.search(fail):
        return True, "PROBE ERROR: %s: status %d without a real '%s' (%s)" % (name, rc, want.strip(), fail or tail(out))
    return False, "probe killed: %s (%s)" % (name, fail[:90])

def build(d, name="", old="", new="", src="dmac.c"):
    """Builds a copy of dmac in D, with OLD replaced by NEW in SRC; returns its path."""
    os.makedirs(d, exist_ok=True)
    for f in os.listdir(SRC):
        if f.endswith((".c", ".h")):
            open(os.path.join(d, f), "w").write(open(os.path.join(SRC, f)).read())
    if old:
        p = os.path.join(d, src); s = open(p).read()
        for o, n in zip(*([old, new] if isinstance(old, list) else [[old], [new]])): # a list edits the source in several places
            assert o in s, name
            s = s.replace(o, n)
        if "wait(&w)" in str(new): s = s.replace("#include <unistd.h>", "#include <unistd.h>\n#include <sys/wait.h>")
        open(p, "w").write(s)
    env = dict(ENV, DMAC_SRC=d, OUT=os.path.join(d, "o"))
    return subprocess.run([os.path.join(SRC, "build.sh")], env=env, capture_output=True, text=True, check=True).stdout.split()[-1]

def run(script, need, dmac, out):
    """Runs SCRIPT with DMAC; returns its status and stdout."""
    # the bundle probes need no engine: only part 1 of bundle.sh, the plist and refusal rows
    env = dict(ENV, DMAC=dmac, OUT=out, PART="plist", DMAC_SRC=os.path.dirname(os.path.dirname(dmac))) # the unit test builds that source
    if need: env["D_ONLY"] = need[1][:-1] # the diff.sh scripts then run that case only
    r = subprocess.run([os.path.join(HERE, script)], env=env, capture_output=True, text=True, errors="replace")
    return r.returncode, r.stdout

def probe(i):
    """Runs probe i; returns (failed, line)."""
    name, need, (old, new), script, *src = PROBES[i]
    why = need and missing(need)
    if why:
        if need[0] in REQ:
            return True, "FAIL probe '%s': %s and REQUIRE=%s" % (name, why, ",".join(sorted(REQ)))
        return False, "SKIP probe '%s': %s" % (name, why)
    if broken[script, need]:
        return True, "PROBE ERROR: %s: %s" % (name, broken[script, need])
    d = os.path.join(scratch, "p%d" % i)
    return verdict(name, need, *run(script, need, build(d, name, old, new, *src), os.path.join(d, "e")))

try: # DMAC_TEST_JOBS caps the parallel runs; anything but a positive number means 4
    JOBS = max(1, int(os.environ.get("DMAC_TEST_JOBS") or 4))
except ValueError:
    JOBS = 4
fails = 0
with ThreadPoolExecutor(JOBS) as pool: # each run has its own dir; DMAC_TEST_JOBS caps them
    # every row must pass with the unmutated dmac first
    rows = list(dict.fromkeys((p[3], p[1]) for p in PROBES if not (p[1] and missing(p[1]))))
    good = build(os.path.join(scratch, "base"))
    broken = dict(zip(rows, pool.map(lambda k: baseline_error(*rows[k], *run(*rows[k], good, os.path.join(scratch, "base%d" % k))), range(len(rows)))))
    killed = skipped = 0
    for failed, line in pool.map(probe, range(len(PROBES))):
        print(line, flush=True); fails += failed
        killed += line.startswith("probe killed"); skipped += line.startswith("SKIP")
print("probes: %d killed, %d skipped, %d failed of %d" % (killed, skipped, fails, len(PROBES)))  # ci.sh shows this last line
sys.exit(1 if fails else 0)
