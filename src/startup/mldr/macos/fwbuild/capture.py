# SPDX-License-Identifier: GPL-3.0-only
# Runs capture.cmake under `cmake -P` for one library and returns the SOURCES of its target, in order. CMake does the reading, so the
# result is what CMake computes; what it cannot run, or what could silently differ, fails loud (the checks below).
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from util import GUEST, Fail, words  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
END = "TP-CAPTURE-END"  # the configure stops here, so it never generates
MODULES = ["darling_lib", "darling_stub_pch", "darling_exe", "darling_static_lib", "darling_bundle", "darling_prefpane", "darling_framework"]  # what Darling's src/CMakeLists.txt includes for libraries
PINS_HIT = set()  # the module_warnings.txt pins the captures of this process hit
SENTINEL = "TP-UNSET-"  # the value of a cfg variable that has no value
OPERATORS = {"NOT", "AND", "OR", "EXISTS", "COMMAND", "DEFINED", "TARGET", "POLICY", "TEST", "IS_NEWER_THAN", "IS_DIRECTORY", "IS_SYMLINK",
             "IS_ABSOLUTE", "MATCHES", "LESS", "GREATER", "EQUAL", "LESS_EQUAL", "GREATER_EQUAL", "STREQUAL", "STRLESS", "STRGREATER",
             "STRLESS_EQUAL", "STRGREATER_EQUAL", "VERSION_LESS", "VERSION_GREATER", "VERSION_EQUAL", "VERSION_LESS_EQUAL",
             "VERSION_GREATER_EQUAL", "IN_LIST", "PATH_EQUAL", "TRUE", "FALSE", "ON", "OFF", "YES", "NO", "Y", "N", "IGNORE", "NOTFOUND"}


HOST_COMMANDS = {"execute_process", "cmake_host_system_information"}  # what they return is this host's, not the real build's
COMPARISONS = {"STREQUAL", "STRLESS", "STRGREATER", "STRLESS_EQUAL", "STRGREATER_EQUAL", "MATCHES", "EQUAL", "LESS", "GREATER", "LESS_EQUAL",
               "GREATER_EQUAL", "VERSION_LESS", "VERSION_GREATER", "VERSION_EQUAL", "VERSION_LESS_EQUAL", "VERSION_GREATER_EQUAL"}


def cmake_path():
    c = shutil.which("cmake")
    if not c:
        raise Fail("cmake is required (Darling's own build needs it too): the source lists are read by running the library's CMakeLists.txt")
    return c


def cmake_quote(v):
    """A cfg value as the inside of a quoted CMake argument: it is data, never code."""
    return re.sub(r'(["\\$@])', r"\\\1", v)


def set_pairs(entry):
    """`set = NAME=VALUE... : reason` -> [(NAME, VALUE)]."""
    names, _, why = entry.partition(" : ")
    if not why.strip():
        raise Fail("set = %s has no reason (write 'NAME=VALUE... : reason')" % entry)
    try:
        pairs = [w.partition("=") for w in shlex.split(names)]
    except ValueError as e:
        raise Fail("set = %s: %s" % (entry, e))
    if any(not sep for _, sep, _ in pairs):
        raise Fail("set = %s: every entry is NAME=VALUE" % entry)
    return [(k, v) for k, _, v in pairs]


def allowed_command(entry):
    m = re.fullmatch(r"(execute_process|cmake_host_system_information)\s*:\s*(\S.*)", entry.strip())
    return m.group(1) if m else None


def allowed_lifts(sec):
    """`allow = target(NAME) : reason` (the real build has the target: a stub is created) and `allow = global_property(NAME) : reason`
    (the property decides no source) lift the refusals check_expanded gives; `off = NAME : reason` also lifts a TARGET test."""
    out = {"target": set(), "global_property": set(), "exists": set()}
    for e in sec.get("allow", []):
        m = re.fullmatch(r"(target|global_property|exists)\((\S+)\)\s*:\s*(\S.*)", e.strip())
        if m:
            out[m.group(1)].add(m.group(2))
    return out


def write_config(path, sec, sub):
    lines = []
    for e in sec.get("set", []):
        for k, v in set_pairs(e):
            lines.append('set(%s "%s")' % (k, cmake_quote(sub(v)) if v else SENTINEL + k))
    allowed = []
    for e in sec.get("allow", []):
        if allowed_command(e):
            continue
        m = re.fullmatch(r"(find_package|pkg_check_modules|target|global_property|exists)\((\S+)\)\s*:\s*(\S.*)", e.strip())
        if not m:
            raise Fail("allow = %r: write 'find_package(NAME) : reason', 'pkg_check_modules(NAME) : reason', 'target(NAME) : reason', "
                       "'global_property(NAME) : reason', 'exists(RELPATH) : reason', 'execute_process : reason' or 'cmake_host_system_information : reason'" % e)
        allowed.append("%s:%s" % (m.group(1), m.group(2)))
        if m.group(1) == "target":
            lines.append("add_library(%s INTERFACE IMPORTED GLOBAL)" % m.group(2))
    lines.append('set(TP_ALLOWED "%s")' % ";".join(allowed))
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def command_text(path, line):
    """The source text of the command that starts at path:line, up to its closing parenthesis."""
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()[line - 1:]
    out, depth = [], 0
    for l in lines:
        out.append(l)
        depth += l.count("(") - l.count(")")
        if depth <= 0:
            break
    return "\n".join(out)


def check_conditions(cmake, trace, skipped, known, name, allowed_commands=(), lifted_exists=()):
    """A bare name in if/elseif/while that nothing set is silently false; macos.cfg must set it or list it as off.
    CMake's own commands (if(COMMAND cmake_policy)) are known. Every file the configure reads counts but Darling's cmake/, CMAKE_ROOT and
    the capture's own (`skipped`): a library's include() of a file outside its directory is as much the library as its CMakeLists.txt."""
    builtins = subprocess.run([cmake, "--help-command-list"], capture_output=True, universal_newlines=True).stdout.split()
    assigned, bad = set(known) | set(builtins), []
    with open(trace) as f:
        for line in f:
            e = json.loads(line)
            if "cmd" not in e:
                continue
            c, a = e["cmd"].lower(), e["args"]
            if skipped(e["file"]):
                continue  # what the modules define is in the snapshot taken when the library starts
            if c == "set" and a:
                assigned.add(a[0])
            elif c == "foreach" and a:
                assigned.update(a[:a.index("IN")] if "IN" in a else a[:1])  # the loop variables; what it loops over is only read
            elif c in ("function", "macro"):
                assigned.update(x for x in a if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", x))
            elif c == "list" and len(a) > 1:
                assigned.add(a[-1] if a[0].upper() in ("LENGTH", "GET", "JOIN", "FIND", "SUBLIST") else a[1])  # LENGTH and GET only read the list
            elif c == "cmake_parse_arguments" and len(a) > 1:
                assigned.update("%s_%s" % (a[0], k) for k in ";".join(a[1:4]).split(";") if k)
            elif c in HOST_COMMANDS and c not in allowed_commands:
                raise Fail("%s: %s:%d: %s() reads or runs something on this host; list it as `allow = %s : reason` in macos.cfg if its result "
                           "decides no source" % (name, os.path.basename(e["file"]), e["line"], c, c))
            elif c == "cmake_language":
                raise Fail("%s: %s:%d: cmake_language() runs code the capture cannot see" % (name, os.path.basename(e["file"]), e["line"]))
            elif c in ("if", "elseif", "while"):
                if any(re.search(r"CMAKE_PROJECT_NAME", tok) for tok in a):
                    raise Fail("%s: %s:%d: %s(%s) tests CMAKE_PROJECT_NAME, which is the capture's project here, not Darling's"
                               % (name, os.path.basename(e["file"]), e["line"], c, " ".join(a)))
                if any(re.search(r"CMAKE_(SOURCE|BINARY)_DIR", tok) for tok in a) and not any(tok.endswith("/" + x) for tok in a for x in lifted_exists):
                    raise Fail("%s: %s:%d: %s(%s) tests a path under CMAKE_SOURCE_DIR or CMAKE_BINARY_DIR, which here are the capture's throwaway "
                               "directories, so the answer is not the real build's" % (name, os.path.basename(e["file"]), e["line"], c, " ".join(a)))
                prev, text = "", None
                for tok in a:
                    if prev == "TARGET":  # a target name, checked by check_expanded
                        prev = tok
                        continue
                    if prev in COMPARISONS:
                        # the trace has no quotes: a quoted literal is skipped, a bare right operand is a name CMake looks up
                        if prev == "MATCHES":
                            prev = tok
                            continue
                        if text is None:
                            text = command_text(e["file"], e["line"])
                        if '"%s"' % tok in text or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", tok):
                            prev = tok
                            continue
                    prev = tok
                    names = re.findall(r"\$\{([A-Za-z_][A-Za-z0-9_]*)\}", tok) or (
                        [tok] if re.fullmatch(r"([A-Za-z_][A-Za-z0-9_]*|(ENV|CACHE)\{[^}]+\})", tok) and tok not in OPERATORS else [])
                    if any(n not in assigned for n in names):
                        bad.append("%s:%d: %s(%s)" % (os.path.basename(e["file"]), e["line"], c, " ".join(a)))
                        break
    if bad:
        raise Fail("%s: a condition names a variable nothing sets, so CMake took it as false; add it to `set` or `off` in macos.cfg:\n  " % name + "\n  ".join(bad[:8]))


def root_names(libdir, mods):
    """The variables Darling's own parent scopes define (set, option, list outputs), read from the Darling tree next to cmake/ (its root and
    src/ CMakeLists.txt) and every CMakeLists.txt in the directories above the library. A library that reads one the capture gave no value
    reads something the real build had."""
    tree = os.path.dirname(mods)
    files = [os.path.join(tree, "CMakeLists.txt"), os.path.join(tree, "src", "CMakeLists.txt")]
    for f in files:
        if not os.path.isfile(f):
            raise Fail("%s is missing: --darling-cmake must be the cmake/ directory of a Darling tree" % f)
    d = os.path.dirname(libdir)
    while os.path.isfile(os.path.join(d, "CMakeLists.txt")) and d != os.path.dirname(d):
        files.append(os.path.join(d, "CMakeLists.txt"))
        d = os.path.dirname(d)
    names, ident = set(), r"[A-Za-z_][A-Za-z0-9_]*"
    for f in dict.fromkeys(files):
        with open(f, encoding="utf-8", errors="replace") as fh:
            text = re.sub(r"(^|\s)#[^\n]*", "", fh.read())
        names.update(m.group(2) for m in re.finditer(r"(?i)\b(set|option)\s*\(\s*(%s)" % ident, text))
        for m in re.finditer(r"(?i)\blist\s*\(\s*(\w+)\s+([^)]*)\)", text):
            toks = m.group(2).split()
            if toks:
                names.add(toks[-1] if m.group(1).upper() in ("LENGTH", "GET", "JOIN", "FIND", "SUBLIST") else toks[0])
    return {n for n in names if re.fullmatch(ident, n)}


def check_expanded(trace, top, skipped, name, roots, known, off, lifted_props, lifted_exists=()):
    """The same configure with --trace-expand: what a condition or a glob really looked at. The throwaway top directory is empty, so an
    EXISTS or a GLOB below it (through any variable) finds nothing the real tree has; a TARGET test names a target that only the real
    root CMakeLists.txt may have created; a GLOBAL property the library did not set comes from the real root; and any argument that is the
    name of a variable Darling's parent scopes define (roots), to which the capture gave no value (known) and the library has set nothing,
    is read from a scope the capture does not have (the trace is expanded, so composed names are covered)."""
    made, props, where, mine = set(), set(), None, set()
    with open(trace) as fh:
        for line in fh:
            e = json.loads(line)
            if "cmd" not in e:
                continue
            c, a = e["cmd"].lower(), e["args"]
            if c in ("add_library", "add_executable", "add_custom_target") and a:
                made.add(a[0])
            if skipped(e["file"]):
                continue
            where = "%s: %s:%d" % (name, os.path.basename(e["file"]), e["line"])
            if c in ("set", "option", "unset"):
                outs, rest = a[:1], a[1:]
            elif c == "foreach":
                outs = a[:a.index("IN")] if "IN" in a else a[:1]
                rest = a[len(outs):]
            elif c in ("function", "macro"):
                outs, rest = a, []
            else:
                outs, rest = [], a
            for t in rest:
                if t in roots and t not in known and t not in mine:
                    raise Fail("%s: %s(%s) uses %s, which Darling's root or a parent scope of the library defines and the capture gave no value; "
                               "list it as `set` or `off` with a reason in macos.cfg" % (where, c, " ".join(a), t))
            mine.update(outs)
            under = lambda p: os.path.normpath(p).startswith(top + os.sep) or os.path.normpath(p) == top
            if c in ("if", "elseif", "while"):
                for i, t in enumerate(a):
                    if t in ("EXISTS", "IS_DIRECTORY", "IS_SYMLINK", "IS_NEWER_THAN") and i + 1 < len(a) and any(under(p) for p in a[i + 1:i + 3]) and not any(p.endswith("/" + x) for p in a[i + 1:i + 3] for x in lifted_exists):
                        raise Fail("%s: %s(%s) looks below CMAKE_SOURCE_DIR, which here is the capture's empty throwaway directory" % (where, c, " ".join(a)))
                    if t == "TARGET" and (i == 0 or a[i - 1] in ("NOT", "AND", "OR", "(")) and i + 1 < len(a) and a[i + 1] not in made and a[i + 1] not in off:
                        raise Fail("%s: %s(%s) tests a target the library has not created; the real build's root may have" % (where, c, " ".join(a)))
            elif c == "file" and a and a[0] in ("GLOB", "GLOB_RECURSE") and any(under(p) for p in a[1:]):
                raise Fail("%s: file(%s) globs below CMAKE_SOURCE_DIR, which here is the capture's empty throwaway directory" % (where, " ".join(a)))
            elif c == "set_property" and "GLOBAL" in a and "PROPERTY" in a:
                props.add(a[a.index("PROPERTY") + 1])
            elif c == "get_property" and "GLOBAL" in a and "PROPERTY" in a and a[a.index("PROPERTY") + 1] not in props | lifted_props | off:
                raise Fail("%s: get_property(%s) reads a global property the library did not set; the real root may have" % (where, " ".join(a)))


def top_project(out, libdir, mods, target):
    """The throwaway project: the root's architecture setup for the guest, Darling's modules, the cfg, the library, then the dump."""
    return "\n".join([
        "cmake_minimum_required(VERSION 3.13)",
        "project(fwcap NONE)",
        "# the real build's host is Linux of the guest's architecture: the machine the capture runs on (macOS, arm64 or Intel) must not reach a source list",
        "unset(CMAKE_HOST_APPLE)",
        "unset(CMAKE_HOST_WIN32)",
        "set(CMAKE_HOST_UNIX 1)",
        "set(CMAKE_HOST_SYSTEM_NAME Linux)",
        "set(CMAKE_HOST_SYSTEM Linux)",
        "set(CMAKE_HOST_SYSTEM_PROCESSOR %s)" % GUEST["processor"],
        'set(CMAKE_HOST_SYSTEM_VERSION "")',
        "# what the root sets before the modules read it (CMakeLists.txt: CMAKE_OSX_DEPLOYMENT_TARGET, CMAKE_BUILD_TYPE)",
        'set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")',
        'set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "")',
        'set(CMAKE_MODULE_PATH "%s")' % mods,
        'set(DARLING_TOP_DIRECTORY "%s/top")' % out,
        "include(architecture)",
        'set(DARLING_ARCHS %s CACHE STRING "")' % GUEST["arch"],
        "generate_architecture()",
        *["include(%s)" % m for m in MODULES],
        'set(TP_OUT "%s")' % out,
        'include("%s")' % os.path.join(HERE, "capture.cmake"),
        'include("%s/config.cmake")' % out,
        'tp_snapshot("%s/defined.txt" "%s/truthy.txt")' % (out, out),
        'tp_cmake_identity("%s/cmake.txt")' % out,
        'add_subdirectory("%s" lib)' % libdir,
        'file(WRITE "%s/sources.txt" "")' % out,
        "tp_sources(%s)" % target,
        'message(FATAL_ERROR "%s")' % END,
        ""])


def capture(libdir, sec, work, sub, name, mods):
    """Sources of the cfg's `target`, as absolute normalised paths in CMake's order, first copy kept."""
    cmake = cmake_path()
    if not os.path.isfile(os.path.join(mods, "architecture.cmake")):
        raise Fail("%s: --darling-cmake %s is not Darling's cmake/ directory" % (name, mods))
    out, outx = os.path.join(work, "capture"), os.path.join(work, "capture-expand")
    target = one_target(sec)

    def configure(o, expand):
        shutil.rmtree(o, ignore_errors=True)
        os.makedirs(os.path.join(o, "top"))
        write_config(os.path.join(o, "config.cmake"), sec, sub)
        with open(os.path.join(o, "top", "CMakeLists.txt"), "w") as f:
            f.write(top_project(o, libdir, mods, target))
        flags = ["--trace-expand"] if expand else ["--warn-uninitialized", "--check-system-vars"]
        return subprocess.run([cmake, *flags, "--trace-format=json-v1", "--trace-redirect=" + os.path.join(o, "trace.json"),
                               "-S", os.path.join(o, "top"), "-B", os.path.join(o, "build"), "-DCMAKE_SYSTEM_NAME=Linux",
                               "-DCMAKE_SYSTEM_PROCESSOR=" + GUEST["processor"], "-DCMAKE_INSTALL_PREFIX=" + os.path.join(o, "prefix")],
                              env={"PATH": os.environ.get("PATH", "/usr/bin:/bin")}, capture_output=True, universal_newlines=True)

    with ThreadPoolExecutor(2) as pool:  # the second run is the same configure with the arguments expanded in its trace
        r, rx = pool.map(configure, (out, outx), (False, True))
    errors = [b for b in re.split(r"(?=CMake Error)", r.stderr) if b.startswith("CMake Error")]
    stray = [b for b in errors if END not in b]  # an error CMake goes on after (include() of a missing file) still fails the configure
    if END not in r.stderr or stray or not os.path.exists(os.path.join(out, "sources.txt")) or END not in rx.stderr:
        err = (stray or [r.stderr])[0]
        raise Fail("%s: the configure failed before the capture's end:\n%s" % (name, "\n".join(err.splitlines()[:14])))
    with open(os.path.join(out, "cmake.txt")) as f:
        version, root = f.read().split("\n")[:2]
    own = [p for d in (mods, root, HERE, out, outx) if d for p in {os.path.normpath(d), os.path.realpath(d)}]

    def skipped(path):  # Darling's cmake/ modules, CMake's own, and the capture's: not the library's (CMake's files may be links elsewhere)
        return any(p == d or p.startswith(d + os.sep) for p in {os.path.normpath(path), os.path.realpath(path)} for d in own)

    PINS_HIT.update(check_warnings(r.stderr, libdir, mods, name, skipped))
    off = set()
    for e in sec.get("off", []):
        names, _, why = e.partition(" : ")
        if not why.strip():
            raise Fail("off = %s has no reason (write 'NAME... : reason')" % e)
        off.update(names.split())
    allowed_commands = {allowed_command(e) for e in sec.get("allow", [])} - {None}
    known = off | {k for e in sec.get("set", []) for k, _ in set_pairs(e)}
    with open(os.path.join(out, "defined.txt")) as f:
        known |= set(f.read().split())
    check_expanded(os.path.join(outx, "trace.json"), os.path.join(outx, "top"), skipped, name, root_names(libdir, mods), known, off,
                   allowed_lifts(sec)["global_property"], allowed_lifts(sec)["exists"])
    with open(os.path.join(out, "truthy.txt")) as f:
        wrong = sorted(off & set(f.read().split()))
    if wrong:
        raise Fail("%s: off = %s, but that is defined and true in this configure; a library that tests it would not see it off" % (name, " ".join(wrong)))
    check_conditions(cmake, os.path.join(out, "trace.json"), skipped, known, name, allowed_commands, allowed_lifts(sec)["exists"])
    result = []
    with open(os.path.join(out, "sources.txt")) as f:
        for s in f.read().splitlines():
            if (root and root in s) or (version and version in s):
                raise Fail("%s: a source of %s is %s, which contains CMAKE_ROOT or CMAKE_VERSION of the cmake that ran here" % (name, target, s))
            if SENTINEL in s:
                raise Fail("%s: a source of %s is %s: a variable the cfg left unset or empty was used in a path" % (name, target, s))
            if s.startswith(os.path.join(out, "top") + os.sep):
                raise Fail("%s: %s is under CMAKE_SOURCE_DIR, which here is the capture's throwaway project, not Darling's tree" % (name, s))
            if s.startswith(os.path.join(out, "build") + "/"):
                raise Fail("%s: %s is generated in the build directory, which the capture does not run" % (name, s))
            p = os.path.normpath(s)
            if p not in result:
                result.append(p)
    return result


def pinned_module_warnings():
    """module_warnings.txt: the warnings Darling's own cmake/ files give on every configure, one `FILE VARIABLE : reason` per line."""
    pins = set()
    with open(os.path.join(HERE, "module_warnings.txt"), encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#"):
                names, _, why = line.partition(" : ")
                if not why.strip() or len(names.split()) != 2:
                    raise Fail("module_warnings.txt: write 'FILE VARIABLE : reason', not %r" % line)
                pins.add(tuple(names.split()))
    return pins


def check_warnings(stderr, libdir, mods, name, skipped):
    """A warning attributed to a file of the library, or any file it includes from outside its directory (an undefined variable is silently
    empty) fails. So does one from Darling's cmake/ that module_warnings.txt does not pin. CMake's own modules warn a great deal about
    themselves, and the capture's files are ours; neither is the library's (`skipped`)."""
    bad, new, pins = [], [], pinned_module_warnings()
    hit = set()
    for m in re.finditer(r"CMake Warning[^\n]* at ([^\n:]+):(\d+)[^\n]*\n+\s+([^\n]*)", stderr):
        path = os.path.realpath(m.group(1))
        if path.startswith(mods + os.sep):
            var = re.match(r"uninitialized variable '([^']+)'", m.group(3))
            key = (os.path.basename(path), var.group(1) if var else m.group(3))
            hit.add(key)
            if key not in pins:
                new.append("%s:%s: %s" % (os.path.basename(path), m.group(2), m.group(3)))
        elif not skipped(m.group(1)):
            bad.append("%s:%s: %s" % (os.path.relpath(path, libdir), m.group(2), m.group(3)))
    if bad:
        raise Fail("%s: CMake warned about the library's own files (an undefined variable is silently empty):\n  %s" % (name, "\n  ".join(bad[:6])))
    if new:
        raise Fail("%s: Darling's cmake/ gave a warning module_warnings.txt does not pin (the library may have reached it):\n  %s" % (name, "\n  ".join(new[:6])))
    return hit


def one_target(sec):
    t = sec.get("target", [])
    if len(t) != 1 or not re.fullmatch(r"[A-Za-z0-9_.+-]+", t[0]):
        raise Fail("macos.cfg needs exactly one `target = NAME`: the CMake target whose SOURCES are built")
    return t[0]


if __name__ == "__main__":  # capture.py [--arch ARCH] LIBDIR CFG WORKDIR DARLING_CMAKE [PINS_HIT_FILE]: print the target's sources, relative to LIBDIR
    from util import read_cfg, set_guest
    args = sys.argv[1:]
    try:
        if len(args) >= 2 and args[0] == "--arch":
            set_guest(args[1])
            args = args[2:]
        d = os.path.realpath(args[0])
        sec = {k: [x.replace("@ARCH@", GUEST["arch"]) for x in v] for k, v in read_cfg(args[1])["library"].items()}
        for p in capture(d, sec, args[2], lambda t: t.replace("@LIBDIR@", d), os.path.basename(args[1]),
                         os.path.realpath(args[3])):
            print(os.path.relpath(p, d))
        if len(args) > 4:  # the pins this capture hit, one `FILE VARIABLE` per line
            with open(args[4], "w") as f:
                f.write("".join("%s %s\n" % k for k in sorted(PINS_HIT)))
    except Fail as e:
        sys.exit("FAIL: %s" % e)
