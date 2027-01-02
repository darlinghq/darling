#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Import coverage of PEF applications against Darling's Carbon (plan pef-tier2-carbon, section 3).

Readers (this part): what an image exports (nm text), which images it depends on (otool -L style
text), the reach set of an image (itself and its transitive dependencies, because dlsym on a handle
searches those too), and an index of what Darling's headers declare, with the parameters that take a
function pointer.

Inputs are text only: nm output and dependency lists of Darling's own build outputs, the header text of
this repository, and the TSV that src/libpef/tools/pefimports prints. This script never opens a Mach-O
or a PEF file.
"""
import os
import re
import sys

# ---------------------------------------------------------------------------------------------- nm


def parse_nm(text):
    """nm -g text -> {C name: code, data or alias (an indirect re-export)}, defined globals, no leading underscore."""
    if "(for architecture" in text:
        raise ValueError("nm text of a fat file: run nm with one -arch")
    syms = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 3 and re.fullmatch(r"[0-9a-fA-F]+", parts[0]):
            kind, name = parts[1], parts[2]
        elif len(parts) == 2:
            kind, name = parts
        elif len(parts) >= 4 and parts[0] == "I" and parts[2] == "(indirect":
            kind, name = parts[0], parts[1]  # a re-exported alias: "I _memcpy (indirect for __platform_memmove)"
        else:
            continue
        if len(kind) != 1 or not kind.isalpha() or kind in "Uu":
            continue
        if name.startswith("_"):
            name = name[1:]
        if name:
            syms[name] = "code" if kind in "Tt" else "alias" if kind == "I" else "data"
    return syms


def parse_deps(text):
    """otool -L / llvm-objdump --dylibs-used text -> the install names listed, in order."""
    return re.findall(r"^\s+(\S+) \(", text, flags=re.M)


def image_id(install_name):
    return os.path.basename(install_name)


class Image:
    def __init__(self, ident, exports, deps, arch, ppc_slice):
        self.ident = ident
        self.exports = exports
        self.deps = [image_id(d) for d in deps]
        self.arch = arch
        self.ppc_slice = bool(ppc_slice)  # the framework's CMake calls darling_ppc_library()

    @property
    def basis(self):
        return "ppc" if self.arch == "ppc" else "i386-proxy" if self.ppc_slice else "i386"


def load_images(manifest_path):
    """Manifest TSV, one image per line: id, nm file, deps file, arch (ppc|i386), ppc slice (0|1).
    Relative file names are taken from the manifest's directory. A deps file starts with the install name of
    its own image, as otool -L prints it. Fails on a malformed or duplicate line."""
    base = os.path.dirname(os.path.abspath(manifest_path))
    images = {}
    with open(manifest_path) as fh:
        for n, line in enumerate(fh, 1):
            if not line.strip() or line.startswith("#"):
                continue
            f = line.rstrip("\n").split("\t")
            if len(f) != 5 or f[3] not in ("ppc", "i386") or f[4] not in ("0", "1"):
                raise ValueError("%s:%d: want id, nm file, deps file, arch (ppc|i386), ppc slice (0|1)" % (manifest_path, n))
            if f[0] in images:
                raise ValueError("%s:%d: image %s listed twice" % (manifest_path, n, f[0]))
            with open(os.path.join(base, f[2])) as b:
                deps = parse_deps(b.read())
            if not deps or image_id(deps[0]) != f[0]:
                raise ValueError("%s:%d: the first line of %s is not the id of %s" % (manifest_path, n, f[2], f[0]))
            with open(os.path.join(base, f[1])) as a:
                images[f[0]] = Image(f[0], parse_nm(a.read()), deps, f[3], f[4] == "1")
    return images


def reach_set(images, ident):
    """The image and every image it depends on, transitively. Dependencies without an entry in
    images are not followed (their exports are unknown)."""
    seen, stack = set(), [ident]
    while stack:
        cur = stack.pop()
        if cur in seen or cur not in images:
            continue
        seen.add(cur)
        stack.extend(images[cur].deps)
    return seen


def missing_deps(images, idents):
    """Images that the reach sets of idents depend on and the manifest has no entry for."""
    out = set()
    for ident in idents:
        for i in reach_set(images, ident):
            out.update(d for d in images[i].deps if d not in images)
    return sorted(out)


# -------------------------------------------------------------------------------- header index

QUALIFIERS = {"const", "volatile", "struct", "union", "enum", "unsigned", "signed", "register", "restrict",
              "__restrict", "static", "extern", "inline", "__inline__", "CF_EXPORT", "OS_ENUM"}
NEW_UPP = re.compile(r"New\w+UPP$")
# attribute and availability macros that take arguments: never the name of the declared function
ATTRIBUTE = re.compile(r"__attribute__|__declspec|API_\w+|NS_\w+|CF_\w+|AVAILABLE_\w+|DEPRECATED\w*|UNAVAILABLE\w*"
                       r"|__API_\w+|__OSX_\w+|__DARWIN_\w+|__AVAILABILITY\w*|__SWIFT\w*"
                       r"|SPI_\w+|\w+_UNAVAILABLE|DISPATCH_SWIFT\w*|EXTERN_API\w*")
# bounds macros: SIZED_BY(*size) after a parameter's type is not a function pointer
BOUNDS = re.compile(r"\w*(SIZED|COUNTED)_BY\w*", re.I)


def strip_comments(text):
    return re.sub(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*',
                  lambda m: m.group(0) if m.group(0).startswith('"') else " ", text, flags=re.S)


def lp64_value(expr):
    """Truth of a preprocessor condition that mentions __LP64__ on a 32-bit target, or None if it is not
    something this reader evaluates or it depends on another identifier: every other identifier is tried
    as false and as true, and the two results must agree."""
    def evaluate(other):
        e = re.sub(r"defined\s*\(\s*__LP64__\s*\)|defined\s+__LP64__", "0", expr)
        e = re.sub(r"defined\s*\(\s*\w+\s*\)|defined\s+\w+", other, e)
        e = re.sub(r"\b__LP64__\b", "0", e)
        e = re.sub(r"\b[A-Za-z_]\w*\b", other, e)
        e = e.replace("&&", " and ").replace("||", " or ")
        e = re.sub(r"!(?!=)", " not ", e)
        if not re.fullmatch(r"[\s01()andort]*", e) or re.search(r"[01]\s*\(", e):
            return None
        try:
            return bool(eval(e, {"__builtins__": {}}, {}))  # only 0, 1, and, or, not, parentheses
        except Exception:
            return None

    results = {evaluate("0"), evaluate("1")}
    return results.pop() if len(results) == 1 else None


def preprocess(text):
    """Comments and directives removed, #if branches that need __LP64__ dropped (the 32-bit view), and
    #if 0 blocks. Conditions that say nothing about __LP64__ keep every branch. Returns (text,
    function-like macro names)."""
    text = strip_comments(text).replace("\\\n", " ")
    out, macros = [], []
    stack = []  # per open #if: [parent active, decided by __LP64__ so far, a decided branch was taken]
    active = True

    def value(cond):
        if cond.strip() == "0":
            return False
        return lp64_value(cond) if "__LP64__" in cond else None

    for line in text.split("\n"):
        m = re.match(r"\s*#\s*(\w+)\s*(.*)", line)
        if not m:
            if active:
                out.append(line)
            continue
        d, rest = m.groups()
        if d in ("if", "ifdef", "ifndef"):
            name = rest.split()[0] if rest.split() else "1"
            v = value({"ifdef": "defined(%s)" % name, "ifndef": "!defined(%s)" % name}.get(d, rest))
            stack.append([active, v is not None, v is True])
            active = active and v is not False
        elif d == "elif" and stack:
            top = stack[-1]
            v = value(rest)
            if top[1] and top[2]:
                top[1], here = True, False  # an earlier branch was taken
            elif v is None:
                top[1], here = False, True
            else:
                top[1], here, top[2] = True, v, v
            active = top[0] and here
        elif d == "else" and stack:
            top = stack[-1]
            active = top[0] and not (top[1] and top[2])
        elif d == "endif" and stack:
            active = stack.pop()[0]
        elif d == "define" and active:
            dm = re.match(r"(\w+)\(", rest)
            if dm:
                macros.append(dm.group(1))
    return "\n".join(out), macros


def chunks(text):
    """Top-level declarations: text up to ';', with function bodies and braces dropped."""
    text = re.sub(r'extern\s+"C(?:\+\+)?"\s*\{', " ", text)
    text = text.replace("@end", ";")
    out, cur, depth = [], [], 0
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if depth == 0:
            if c == ";":
                out.append("".join(cur))
                cur = []
            elif c == "{":
                head = "".join(cur).rstrip()
                if "(" in head and re.search(r"[)\w]$", head) and not re.match(r"(typedef|enum|struct|union)\b", head):
                    j, d = i, 0  # a function body: skip it, end the chunk
                    while j < n:
                        d += text[j] == "{"
                        d -= text[j] == "}"
                        j += 1
                        if d == 0:
                            break
                    out.append(head)
                    cur = []
                    i = j
                    continue
                cur.append("{}")
                depth = 1
            elif c == "}":
                pass  # the end of an extern "C" block
            else:
                cur.append(c)
        else:
            depth += c == "{"
            depth -= c == "}"
        i += 1
    out.append("".join(cur))
    return [c.strip() for c in out if c.strip()]


def tokens(s):
    return re.findall(r"[A-Za-z_]\w*|\d+|\S", s)


def top_level(toks):
    """Split tokens into top-level items: ('id', text), ('group', name, inner tokens) for an identifier
    followed by a parenthesised group, ('tok', text) for anything else."""
    items, i = [], 0
    while i < len(toks):
        t = toks[i]
        if t == "(":
            depth, j = 1, i + 1
            while j < len(toks) and depth:
                depth += toks[j] == "("
                depth -= toks[j] == ")"
                j += 1
            inner = toks[i + 1:j - 1]
            if items and items[-1][0] == "id":
                items[-1] = ("group", items[-1][1], inner)
            else:
                items.append(("paren", inner))
            i = j
        else:
            items.append(("id", t) if re.match(r"[A-Za-z_]", t) else ("tok", t))
            i += 1
    return items


def split_params(inner):
    params, cur, depth = [], [], 0
    for t in inner:
        depth += t == "("
        depth -= t == ")"
        if t == "," and depth == 0:
            params.append(cur)
            cur = []
        else:
            cur.append(t)
    params.append(cur)
    return [p for p in params if p]


class Decl:
    def __init__(self, name, kind, owner):
        self.name = name
        self.kind = kind  # 'func', 'macro', 'data'
        self.owners = {owner}
        self.callbacks = []  # (parameter index, 'raw' | typedef name)


class HeaderIndex:
    def __init__(self):
        self.decls = {}
        self.fp_typedefs = set()
        self.aliases = {}

    def is_fp(self, name):
        seen = set()
        while name not in seen:
            if name in self.fp_typedefs:
                return True
            seen.add(name)
            name = self.aliases.get(name)
            if name is None:
                return False
        return False

    def add(self, name, kind, owner, callbacks=()):
        d = self.decls.get(name)
        if d is None:
            d = self.decls[name] = Decl(name, kind, owner)
        d.owners.add(owner)
        if kind == "func" and d.kind == "macro":
            d.kind = "func"
        for c in callbacks:
            if c not in d.callbacks:
                d.callbacks.append(c)

    def upp_names(self):
        """Every declared New<X>UPP function or macro."""
        return sorted(n for n in self.decls if NEW_UPP.match(n) and self.decls[n].kind != "data")

    def callback_params(self, name):
        """Parameters of a declared function that take a function pointer: raw (written (*name)(...))
        or a typedef that resolves to one. UPP typedefs are left to the New<X>UPP bridge."""
        d = self.decls.get(name)
        if d is None:
            return []
        return [(i, t) for i, t in d.callbacks if t == "raw" or not t.endswith("UPP")]

    def _typedef(self, toks):
        s = " ".join(toks)
        m = re.search(r"CALLBACK_API\w*\s*\(\s*[^,]*,\s*(\w+)\s*\)", s)
        if m:
            self.fp_typedefs.add(m.group(1))
            return
        m = re.search(r"\(\s*\*+\s*(\w+)\s*\)\s*\(", s)
        if m:
            self.fp_typedefs.add(m.group(1))
            return
        if "(" in toks:
            return
        ids = [t for t in toks[1:] if re.match(r"[A-Za-z_]", t)]
        if "*" in toks or len(ids) < 2 or toks[-1] != ids[-1]:
            return
        target = [t for t in ids[:-1] if t not in QUALIFIERS]
        if target:
            self.aliases[ids[-1]] = target[-1]

    def _params(self, inner):
        found = []
        for i, p in enumerate(split_params(inner)):
            if any(t == "(" and p[k + 1:k + 2] == ["*"] and p[k + 2:k + 3] != ["*"] and not BOUNDS.fullmatch(p[k - 1])
                   for k, t in enumerate(p)):
                found.append((i, "raw"))  # (*name)(...), not a pointer to one
                continue
            if "*" in p:
                continue
            ids = [t for t in p if re.match(r"[A-Za-z_]", t) and t not in QUALIFIERS]
            for t in (ids[:-1] if len(ids) > 1 else ids):
                if self.is_fp(t):
                    found.append((i, t))
                    break
        return found

    def scan(self, text, owner):
        text, macros = preprocess(text)
        for m in macros:
            self.add(m, "macro", owner)
        decls = []
        for c in chunks(text):
            toks = tokens(c)
            if not toks or toks[0] in "-+@":
                continue
            if toks[0] == "typedef":
                self._typedef(toks)
                continue
            decls.append(toks)
        for toks in decls:  # after every typedef of this file is known
            items = top_level(toks)
            # an Objective-C property is not a C function, also where a macro in front of it shares its chunk
            if any(a == ("tok", "@") and b[1] == "property" for a, b in zip(items, items[1:])):
                continue
            groups = [(k, it) for k, it in enumerate(items) if it[0] == "group"]
            decl = None
            for k, it in groups:
                if it[2][:1] == ["*"]:  # void (*signal(int, void (*)(int)))(int): returns a function pointer
                    decl = next((x for x in top_level(it[2]) if x[0] == "group"), None)
                    break
                before = [x for x in items[:k] if x[0] != "tok" or x[1] not in "*"]
                if before and not ATTRIBUTE.fullmatch(it[1]):
                    decl = it
                    break
            if decl is not None:
                self.add(decl[1], "func", owner, self._params(decl[2]))
            elif not groups and any(x == ("id", "extern") or (x[0] == "id" and x[1].endswith(("EXPORT", "EXTERN"))) for x in items):
                ids = [x[1] for x in items if x[0] == "id" and x[1] not in QUALIFIERS]
                if len(ids) >= 2:
                    self.add(ids[-1], "data", owner)

    def scan_tree(self, root, owner_of):
        """Every .h under root, symbolic links followed (framework-include/ is made of them; owner_of sees
        the path through the link). A link back to the directory it is in or to an ancestor is not entered."""
        if os.path.isfile(root) and root.endswith(".h"):  # one header, such as xnu's sys/signal.h
            with open(root, errors="replace") as fh:
                self.scan(fh.read(), owner_of(root))
            return
        if not os.path.isdir(root):
            raise FileNotFoundError("header root %s is not a directory or a .h file" % root)
        for dirpath, dirs, files in os.walk(root, followlinks=True):
            here = os.path.realpath(dirpath)
            dirs[:] = sorted(d for d in dirs if not (here + os.sep).startswith(os.path.realpath(os.path.join(dirpath, d)) + os.sep))
            for f in sorted(files):
                if f.endswith(".h") and os.path.isfile(os.path.join(dirpath, f)):
                    p = os.path.join(dirpath, f)
                    with open(p, errors="replace") as fh:
                        self.scan(fh.read(), owner_of(p))


def owner_of_header(path):
    """The framework a header belongs to: the directory that holds the nearest 'include' ancestor, or the
    first directory under framework-include/, the framework of a .framework/.../Headers path, or
    sdk-usr-include for the SDK's usr/include."""
    parts = os.path.normpath(path).split(os.sep)
    for k, part in enumerate(parts):
        if part.endswith(".framework") and {"Headers", "PrivateHeaders"} & set(parts[k + 1:-1]):
            return part[:-len(".framework")]
        if part.endswith(".sdk") and parts[k + 1:k + 3] == ["usr", "include"]:
            return "sdk-usr-include"
    if "framework-include" in parts:
        k = parts.index("framework-include")
        return parts[k + 1] if k + 2 < len(parts) else "framework-include"
    for k in range(len(parts) - 2, 0, -1):
        if parts[k] == "include":
            return parts[k - 1]
    return os.path.basename(os.path.dirname(path))


# ------------------------------------------------------------------------------ join and report
# Section 4.1 of the plan: the CFM library names that map to a group of Mach-O images, in walk order.
# Image ids are the base names of the install names. A name not in the table has no counterpart.
TOOLBOX = ["HIToolbox", "QD", "HIServices", "CarbonCore", "AE", "LaunchServices", "OSServices", "CarbonSound",
           "CoreFoundation", "NavigationServices", "CommonPanels"]
GROUPS = {
    "StdCLib": ["libSystem.B.dylib"],
    "MathLib": ["libSystem.B.dylib", "CarbonCore"],
    "UnicodeConverter": ["CarbonCore"], "TextCommon": ["CarbonCore"], "UnicodeUtilitiesLib": ["CarbonCore"],
    "ThreadsLib": ["CarbonCore"],
    "IconServicesLib": ["HIServices", "LaunchServices"],
    "ATSUnicodeLib": ["ATS"], "NavigationLib": ["NavigationServices"], "QuickTimeLib": ["QuickTime"],
    "OTClientLib": ["OSServices"], "OTClientUtilLib": ["OSServices"], "OTGlobalLib": ["OSServices"],
    "OTInetClientLib": ["OSServices"], "OTNativeClientLib": ["OSServices"], "OTStreamUnixLib": ["OSServices"],
    "OTUtilityLib": ["OSServices"], "OTXTILib": ["OSServices"],
    # QuickDraw 3D, implemented by Quesa; its name has the Mac Roman trademark sign, which pefimports writes as a backslash and xAA
    "QuickDraw\\xAA 3D": ["Quesa"], "Quesa": ["Quesa"],
    # QuickDraw 3D RAVE (the 3D rasterization API), implemented by RAVE.framework
    "QuickDraw\\xAA 3D Accelerator": ["RAVE"],
    # InputSprocket, the input abstraction of games (PowerPC only)
    "InputSprocketLib": ["InputSprocket"],
    # Carbon CFM keeps the classic stub-library names for OpenGL, AGL's memory manager and GLU
    "OpenGLLibrary": ["AGL", "OpenGL"], "OpenGLMemory": ["AGL"], "OpenGLUtility": ["OpenGL"],
    # libraries of their own in the availability comments of the public headers
    "AppleScriptLib": ["OpenScripting"], "ColorPickerLib": ["CommonPanels"], "ColorSyncLib": ["ColorSyncLegacy", "QD"],
    "CSScriptingLib": ["ColorSyncLegacy", "QD"], "FindByContent": ["FindByContent"], "FontManager": ["ATS", "QD"],
    "FontSyncLib": ["ATS"], "HTMLRenderingLib": ["HTMLRendering"], "InternetConfig": ["HIServices"],
    "KeychainLib": ["SecurityHI", "OSServices"], "NSLPPCLib": ["OSServices", "CommonPanels"], "URLAccessLib": ["SecurityHI"],
    "QuickTimeVRLib": ["QuickTime"], "SpeechRecognitionLib": ["SpeechRecognition"],
}
for _name in ("CFragManager", "CollectionsLib", "DebugLib", "FoldersLib", "LocalesLib", "MPDiagnostics", "MPLibrary",
              "TextEncodingConverter", "UTCUtils", "UnicodeUtilitiesCoreLib"):
    GROUPS[_name] = ["CarbonCore"]
for _name in ("CarbonLib", "InterfaceLib", "AppearanceLib", "ControlsLib", "WindowsLib", "DragLib", "ContextualMenu",
              "DialogsLib", "DisplayLib68k", "KeyboardsLib", "MenusLib", "NQD", "PowerMgrLib", "QuickDrawText", "Textension", "Translation"):
    GROUPS[_name] = TOOLBOX

# Names the bridge inside LaunchCFMApp answers itself (plan tasks C2, E1 and E3; C4's adapters are cfm_adapters.inc).
# PORT_WRAPPERS are the calls that make a port current, which cfm_bridge.c wraps (E3); test_coverage.py checks the list
# against that table.
PORT_WRAPPERS = ("SetPort", "SetGWorld", "SetPortWindowPort", "SetPortDialogPort")
DATA_BRIDGES = {"qd": "E1"}
BRIDGE_UPP, BRIDGE_PORT, BRIDGE_ADAPTER = "C2", "E3", "C4"
ADAPTERS_INC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "src", "frameworks", "Carbon",
                            "LaunchCFMApp", "cfm_adapters.inc")

PRESENT_PPC, I386_ONLY, OUTSIDE_GROUP = "PRESENT_PPC", "PRESENT_I386_ONLY", "PRESENT_OUTSIDE_GROUP"
NOT_EXPORTED, NOT_DECLARED, NO_LIBRARY = "DECLARED_NOT_EXPORTED", "NOT_DECLARED", "NO_LIBRARY"
BRIDGE, WEAK_OK = "BRIDGE", "WEAK_OK"
STATUSES = [PRESENT_PPC, BRIDGE, I386_ONLY, OUTSIDE_GROUP, NOT_EXPORTED, NOT_DECLARED, NO_LIBRARY, WEAK_OK]
FATAL = (NOT_DECLARED, NO_LIBRARY)  # a strong import of this kind puts the application out of scope


class Import:
    FIELDS = ["file", "library_index", "library", "library_weak", "library_old_imp", "library_current", "symbol",
              "class", "symbol_weak"]

    def __init__(self, row):
        self.file, _, self.library, lw, _, _, self.symbol, cls, sw = row
        self.cls = int(cls)
        self.weak = lw == "1" or sw == "1"


def read_imports(text):
    """The TSV of pefimports -> [Import]. Fails on a wrong header or a line that is not nine fields."""
    lines = text.splitlines()
    if not lines or lines[0].split("\t") != Import.FIELDS:
        raise ValueError("not pefimports output: the header line is wrong")
    out = []
    for n, line in enumerate(lines[1:], 2):
        row = line.split("\t")
        if len(row) != len(Import.FIELDS) or row[7] not in ("0", "1", "2", "3", "4") or row[3] not in ("0", "1") or row[8] not in ("0", "1"):
            raise ValueError("line %d: not a pefimports row" % n)
        out.append(Import(row))
    return out


class Result:
    def __init__(self, status, needs=(), inner=None, owner=None, ambiguous=()):
        self.status = status  # one of STATUSES, with the detail in text: BRIDGE(C2), PRESENT_I386_ONLY(ATS)
        self.needs = set(needs)  # ('F', image), ('map', image), ('bridge', task), ('gap', owner)
        self.inner = inner  # for WEAK_OK: the status it hides
        self.owner = owner
        self.ambiguous = tuple(ambiguous)

    @property
    def kind(self):
        return self.status.split("(")[0]


class Coverage:
    def __init__(self, images, index, groups=None, adapters=None):
        self.images, self.index = images, index
        self.adapters = {} if adapters is None else adapters  # (CFM library, function) -> parameter an adapter converts
        self.groups = GROUPS if groups is None else groups
        for lib, group in self.groups.items():
            for ident in group:
                if ident not in images:
                    raise ValueError("library %s maps to image %s, which the manifest does not list" % (lib, ident))
        self._reach = {}
        self._upp = set(index.upp_names())

    def reach(self, ident):
        if ident not in self._reach:
            self._reach[ident] = reach_set(self.images, ident)
        return self._reach[ident]

    def bridge(self, imp, uses_qd=False):
        """The bridge task that answers this import by itself, or None. The port wrappers exist to keep
        qd.thePort current (plan, Revision 2, N1), so only an application that imports qd is counted as needing them. The
        resolver bridges them for every application, by library and name (InterfaceLib and CarbonLib rows; the two
        Carbon calls only from CarbonLib), while this report matches the name in any library. It deliberately does not
        mirror the resolver for an application without qd: there the images' own answer is the one that matters."""
        name = imp.symbol
        if imp.cls == 1 and name in DATA_BRIDGES:
            return DATA_BRIDGES[name]
        if uses_qd and name in PORT_WRAPPERS:
            return BRIDGE_PORT
        m = re.fullmatch(r"(New|Dispose)(\w+)UPP", name)
        if m and "New%sUPP" % m.group(2) in self._upp:
            return BRIDGE_UPP
        return None

    def unadapted(self, imp):
        """The function-pointer parameters of an import that no adapter converts (cfm_adapters.inc names one per row)."""
        done = self.adapters.get((imp.library, imp.symbol))
        return [(i, t) for i, t in self.index.callback_params(imp.symbol) if i != done]

    def presence(self, library, name):
        """Where name is found for a library: (status, defining images)."""
        group = self.groups.get(library)
        if group is None:
            return NO_LIBRARY, []
        defs = sorted({i for g in group for i in self.reach(g) if name in self.images[i].exports})
        if not defs:
            outside = sorted(i for i, im in self.images.items() if name in im.exports)
            if outside:
                ppc = [i for i in outside if self.images[i].ppc_slice]
                return (OUTSIDE_GROUP, ppc) if ppc else (I386_ONLY, outside)
            return (NOT_EXPORTED if name in self.index.decls else NOT_DECLARED), []
        if any(self.images[i].ppc_slice for i in defs):
            return PRESENT_PPC, defs
        return I386_ONLY, defs

    def classify(self, imp, uses_qd=False):
        task = self.bridge(imp, uses_qd)
        if task is not None:
            res = Result("%s(%s)" % (BRIDGE, task), [("bridge", task)])
        else:
            kind, defs = self.presence(imp.library, imp.symbol)
            owner = ",".join(sorted(self.index.decls[imp.symbol].owners)) if imp.symbol in self.index.decls else None
            if kind == PRESENT_PPC:
                res = Result(kind)
                if self.unadapted(imp):
                    res.needs.add(("bridge", BRIDGE_ADAPTER))
            elif kind in (I386_ONLY, OUTSIDE_GROUP):
                res = Result("%s(%s)" % (kind, defs[0]), [("F" if kind == I386_ONLY else "map", defs[0])])
                if self.unadapted(imp):
                    res.needs.add(("bridge", BRIDGE_ADAPTER))
            elif kind == NOT_EXPORTED:
                res = Result(kind, [("gap", owner)], owner=owner)
            else:
                res = Result(kind)
            if len(defs) > 1:
                res.ambiguous = tuple(defs)
        if imp.weak and res.kind not in (PRESENT_PPC, BRIDGE):
            res = Result(WEAK_OK, inner=res.status, ambiguous=res.ambiguous)
        return res


def verdict(results):
    """IN, IN-pending(detail) or OUT for the strong imports of one sample (plan, Revision 2, N3)."""
    strong = [r for imp, r in results if not imp.weak]
    if any(r.kind in FATAL for r in strong):
        return "OUT"
    needs = sorted({n for r in strong for n in r.needs})
    if not needs:
        return "IN"
    parts = []
    for tag in ("F", "map", "bridge", "gap"):
        items = sorted({v for t, v in needs if t == tag})
        if items:
            parts.append("%s(%s)" % (tag, ",".join(items)))
    return "IN-pending-" + "+".join(parts)


def analyse(cov, imports):
    """{file: [(Import, Result)]}, in file order."""
    out = {}
    qd_files = {imp.file for imp in imports if imp.cls == 1 and imp.symbol in DATA_BRIDGES}
    for imp in imports:
        out.setdefault(imp.file, []).append((imp, cov.classify(imp, imp.file in qd_files)))
    return out


def emit_upp_names(index):
    if not index.upp_names():
        raise ValueError("no New<X>UPP declaration found in the headers")
    return "".join('"%s",\n' % n for n in index.upp_names())


# Header directories under src/frameworks that are private to a framework and its helpers, not API a PEF program can import:
# WebKit's runner protocol (src/frameworks/WebKit/RunnerProtocol), shared by WebKit's 32-bit slices and its 64-bit runner.
PRIVATE_HEADER_OWNERS = {"RunnerProtocol"}

CALLBACKS_BANNER = """/* SPDX-License-Identifier: GPL-3.0-only */
/* Generated by tests/ppc-cfm/coverage/coverage.py --emit-callback-params from the headers of the tree, libc, libpthread and
   xnu's sys/signal.h: every function with a parameter that is a function pointer (written out, or a typedef that resolves to
   one) except a typedef whose name ends in UPP, the New<X>UPP functions, which their own bridge answers, the launcher's own
   headers and the private protocol headers of WebKit and its runner (a PEF program imports none of them). Rows are
   the name and the bit set of those parameters (bit i is parameter i), sorted by name for cfm_adapt.c's search. Do not edit:
   the ctest cfm_callbacks_fresh regenerates it. */
"""


def emit_callback_params(index):
    """The text of cfm_callbacks.inc: one row per declared function that has a callback parameter."""
    rows = []
    for name in sorted(index.decls):
        params = sorted({i for i, _ in index.callback_params(name)})
        if not params or NEW_UPP.match(name) or index.decls[name].owners <= {"LaunchCFMApp"}:
            continue
        if index.decls[name].owners <= PRIVATE_HEADER_OWNERS:
            continue
        if params[-1] > 31:
            raise ValueError("%s: parameter %d takes a procedure pointer, and the table holds 32" % (name, params[-1]))
        rows.append('{ "%s", 0x%Xu },\n' % (name, sum(1 << i for i in params)))
    if not rows:
        raise ValueError("no function with a function-pointer parameter found in the headers")
    return CALLBACKS_BANNER + "".join(rows)


def load_adapters(text):
    """cfm_adapters.inc -> {(CFM library, function): parameter}. Fails on a duplicate row or on a file with no rows."""
    rows = {}
    for m in re.finditer(r"^CFM_ADAPT\((\w+), (\w+), (\d+), \w+\)$", text, flags=re.M):
        key = (m.group(1), m.group(2))
        if key in rows:
            raise ValueError("cfm_adapters.inc has two rows for %s %s" % key)
        rows[key] = int(m.group(3))
    if not rows:
        raise ValueError("cfm_adapters.inc has no CFM_ADAPT rows")
    return rows


def report(cov, analysed, top=40):
    lines = []
    bases = {}
    for im in cov.images.values():
        bases.setdefault(im.basis, []).append(im.ident)
    lines.append("Presence, not behaviour: a function that returns an error code counts as present.")
    lines.append("Export basis: " + "; ".join("%s: %d images" % (b, len(v)) for b, v in sorted(bases.items())))
    if "i386-proxy" in bases:
        lines.append("i386-proxy: the framework has a ppc slice, its i386 build of the same sources stands in for it.")
    lines.append("")
    cols = ["PRESENT_PPC", "BRIDGE", "I386_ONLY", "OUTSIDE", "NOT_EXPORTED", "NOT_DECLARED", "NO_LIBRARY", "WEAK_OK"]
    lines.append("\t".join(["sample", "total", "strong", "weak"] + cols + ["verdict"]))
    for f, res in analysed.items():
        counts = [sum(1 for _, r in res if r.kind == s) for s in STATUSES]
        weak = sum(1 for imp, _ in res if imp.weak)
        lines.append("\t".join([f, str(len(res)), str(len(res) - weak), str(weak)] + [str(c) for c in counts]
                               + [verdict(res)]))
    lines.append("")
    lines.append("Class 1 (data) imports per sample, with status:")
    for f, res in analysed.items():
        data = ["%s %s" % (imp.symbol, r.status) for imp, r in res if imp.cls == 1]
        lines.append("  %s: %s" % (f, ", ".join(data) if data else "none"))
    lines.append("")
    lines.append("Weak imports that are present, so a weak feature switches on (plan 4.3):")
    for f, res in analysed.items():
        names = sorted(imp.symbol for imp, r in res if imp.weak and r.kind in (PRESENT_PPC, BRIDGE))
        lines.append("  %s: %s" % (f, ", ".join(names) if names else "none"))
    lines.append("")
    lines.append("CFM libraries with no group in the table (strong ones put a sample out):")
    for f, res in analysed.items():
        libs = sorted({imp.library for imp, r in res if NO_LIBRARY in (r.kind, r.inner)})
        lines.append("  %s: %s" % (f, ", ".join(libs) if libs else "none"))
    lines.append("")
    lines.append("Callback-taking strong imports per sample (adapters, task C4):")
    for f, res in analysed.items():
        names = sorted({imp.symbol for imp, r in res if not imp.weak and ("bridge", BRIDGE_ADAPTER) in r.needs})
        lines.append("  %s: %s" % (f, ", ".join(names) if names else "none"))
    lines.append("")
    used = sorted({i for g in cov.groups.values() for i in g if i in cov.images})
    gone = missing_deps(cov.images, used)
    lines.append("Dependencies of the group images with no manifest entry (their exports are not counted): "
                 + (", ".join(gone) if gone else "none"))
    lines.append("")
    amb = sorted({(imp.symbol, r.ambiguous) for res in analysed.values() for imp, r in res if r.ambiguous})
    lines.append("Symbols reached through more than one image (the report does not say which one wins): "
                 + (", ".join("%s in %s" % (s, "/".join(a)) for s, a in amb) if amb else "none"))
    lines.append("")
    missing = {}
    for f, res in analysed.items():
        for imp, r in res:
            if r.kind not in (I386_ONLY, OUTSIDE_GROUP, NOT_EXPORTED, NOT_DECLARED, NO_LIBRARY):
                continue
            if r.kind in (I386_ONLY, OUTSIDE_GROUP):
                where = r.status[r.status.index("(") + 1:-1]
            else:
                where = r.owner or "(undeclared)"
            missing.setdefault((where, imp.symbol, r.kind), set()).add(f)
    lines.append("Missing strong symbols, by framework then number of samples importing them (top %d):" % top)
    lines.append("\t".join(["framework", "symbol", "status", "samples"]))
    ranked = sorted(missing.items(), key=lambda kv: (-len(kv[1]), kv[0][0], kv[0][1]))
    for (where, sym, kind), files in sorted(ranked[:top], key=lambda kv: (kv[0][0], -len(kv[1]), kv[0][1])):
        lines.append("\t".join([where, sym, kind, str(len(files))]))
    if len(ranked) > top:
        lines.append("(%d more)" % (len(ranked) - top))
    return "\n".join(lines) + "\n"


def positive(text):
    import argparse
    if not text.isdigit() or int(text) < 1:
        raise argparse.ArgumentTypeError("%r is not a positive number" % text)
    return int(text)


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--manifest", help="image manifest TSV (see load_images)")
    ap.add_argument("--headers", action="append", default=[], help="directory of headers, or one .h file, to index (repeatable)")
    ap.add_argument("--imports", action="append", default=[], help="pefimports output (repeatable)")
    ap.add_argument("--top", type=positive, default=40)
    ap.add_argument("--emit-upp-names", metavar="FILE", help="write the declared New<X>UPP names and stop")
    ap.add_argument("--emit-callback-params", metavar="FILE", help="write cfm_callbacks.inc and stop")
    ap.add_argument("--adapters", default=ADAPTERS_INC, help="cfm_adapters.inc, the parameters that have an adapter")
    a = ap.parse_args(argv)
    try:
        index = HeaderIndex()
        for h in a.headers:
            index.scan_tree(h, owner_of_header)
        if not index.decls:
            raise ValueError("no declarations found: give --headers")
        if a.emit_upp_names:
            names = emit_upp_names(index)
            with open(a.emit_upp_names, "w") as fh:
                fh.write(names)
            return 0
        if a.emit_callback_params:
            text = emit_callback_params(index)
            with open(a.emit_callback_params, "w") as fh:
                fh.write(text)
            return 0
        if not a.manifest or not a.imports:
            ap.error("--manifest and --imports are required")
        imports, seen = [], set()
        for p in a.imports:
            with open(p) as fh:
                more = read_imports(fh.read())
            again = sorted(seen & {imp.file for imp in more})
            if again:
                raise ValueError("%s lists %s again: sample names must be unique across --imports" % (p, again[0]))
            seen.update(imp.file for imp in more)
            imports.extend(more)
        with open(a.adapters) as fh:
            adapters = load_adapters(fh.read())
        cov = Coverage(load_images(a.manifest), index, adapters=adapters)
        sys.stdout.write(report(cov, analyse(cov, imports), a.top))
    except (OSError, ValueError) as e:
        sys.stderr.write("coverage.py: %s\n" % e)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
