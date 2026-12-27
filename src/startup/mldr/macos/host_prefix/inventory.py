#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""inventory.py PREFIX USES_DIR OUT_DIR LIBC_INCLUDE TARGET: for each package, which of the names cocotron uses are functions of the real header.

Parses the installed headers with clang (the AST and the macro table), compiled against our private libc headers only (LIBC_INC
and the clang resource dir, -nostdinc). A name used as a macro counts through the functions its body calls
(png_jmpbuf calls png_set_longjmp_fn). Writes OUT_DIR/<pkg>.tsv: "name<TAB>kind<TAB>return class<TAB>via<TAB>parameter classes".
kind: function, variable, type, macro or foreign (not in the package's headers: cocotron's own name).
return class: void, int (any integer or enum), ptr, float, struct.
"""
import glob, json, os, re, subprocess, sys

def read_table(path):
    rows = []
    for line in open(path, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        rows.append(line.rstrip("\n").split("\t"))
    return rows

def umbrella(prefix, incdirs, spec):
    files = []
    excl = set()
    for item in spec.split():
        if item.startswith("!"):
            excl.add(item[1:])
    for item in spec.split():
        if item.startswith("!"):
            continue
        if "*" in item:
            for d in incdirs:
                for f in sorted(glob.glob(os.path.join(prefix, "include", d, item))):
                    rel = os.path.relpath(f, os.path.join(prefix, "include", d))
                    if rel not in excl:
                        files.append(rel)
        else:
            files.append(item)
    return files

def resolve(t, typedefs):
    for _ in range(20):
        base = re.sub(r"^(const |volatile )+", "", t)
        if base in typedefs:
            t = typedefs[base]
        else:
            return base
    return t

def retclass(desugared, typedefs):
    desugared = re.sub(r"__attribute__\(\([^()]*(\([^()]*\))?[^()]*\)\)\s*", "", desugared)
    # "RET (PARAMS)": the return type is the text before the parameter list of the outermost function type
    depth = 0
    for i in range(len(desugared) - 1, -1, -1):
        c = desugared[i]
        if c == ")":
            depth += 1
        elif c == "(":
            depth -= 1
            if depth == 0:
                ret = desugared[:i].strip()
                break
    else:
        return "struct"
    return tclass(resolve(ret, typedefs))

def tclass(ret):
    ret = re.sub(r"(?<=\*)\s*(__restrict|restrict|const|volatile)\b", "", ret).strip()
    if ret == "void":
        return "void"
    if re.search(r"\(\*\)\(", ret) or ret.endswith("]"):
        return "ptr"
    if ret.endswith("*"):
        return "ptr"
    if ret in ("float", "double", "long double"):
        return "float"
    if re.fullmatch(r"(const |volatile )*(unsigned |signed )?(char|short|int|long|long long|_Bool|__int128)|(const )?(enum \w+)", ret):
        return "int"
    if re.fullmatch(r"(const )?(u?int(8|16|32|64)_t|size_t|ssize_t|ptrdiff_t|intptr_t|uintptr_t)", ret):
        return "int"
    return "struct"

def main(prefix, uses_dir, out_dir, libc_inc, target):
    res = subprocess.check_output(["clang", "-print-resource-dir"], text=True).strip() + "/include"
    os.makedirs(out_dir, exist_ok=True)
    pkgs = {r[0]: r for r in read_table(os.path.join(os.path.dirname(os.path.abspath(__file__)), "headers.tsv"))}
    for pkg, r in pkgs.items():
        incdirs = r[5].split()
        files = umbrella(prefix, incdirs, r[4])
        tu = "".join("#include <%s>\n" % f for f in files)
        flags = ["-target", target, "-nostdinc", "-isystem", libc_inc, "-isystem", res]
        for d in incdirs:
            flags += ["-I", os.path.normpath(os.path.join(prefix, "include", d))]
        tupath = os.path.join(out_dir, pkg + ".tu.c")
        with open(tupath, "w") as fh:
            fh.write(tu)
        ast = json.loads(subprocess.check_output(["clang", "-fsyntax-only", "-Xclang", "-ast-dump=json"] + flags + [tupath]))
        macros = {}
        for line in subprocess.check_output(["clang", "-dM", "-E"] + flags + [tupath], text=True).split("\n"):
            m = re.match(r"#define (\w+)(\([^)]*\))? ?(.*)", line)
            if m:
                macros[m.group(1)] = m.group(3)
        funcs, vars_, types, typedefs = {}, set(), set(), {}
        cur, ours = "", set()
        for n in ast.get("inner", []):
            for loc in (n.get("loc", {}), n.get("range", {}).get("begin", {}), n.get("range", {}).get("end", {})):
                if "file" in loc:
                    cur = loc["file"]
            if os.path.realpath(cur).startswith(os.path.realpath(prefix) + os.sep) and n.get("name"):
                ours.add(n["name"])
        for n in ast.get("inner", []):
            if n.get("kind") == "TypedefDecl" and n.get("name"):
                typedefs[n["name"]] = n["type"].get("desugaredQualType") or n["type"]["qualType"]
        for n in ast.get("inner", []):
            k, name = n.get("kind"), n.get("name")
            if k == "EnumDecl":
                for e in n.get("inner", []):
                    if e.get("kind") == "EnumConstantDecl":
                        types.add(e["name"])
            if not name:
                continue
            if k == "FunctionDecl":
                t = n.get("type", {})
                ps = [tclass(resolve(q["type"]["qualType"], typedefs)) for q in n.get("inner", []) if q.get("kind") == "ParmVarDecl"]
                if "..." in t["qualType"].rsplit(")", 1)[0].split("(", 1)[-1] or t["qualType"].rstrip().endswith("...)"):
                    ps.append("...")
                funcs[name] = (retclass(t["qualType"], typedefs), ",".join(ps))
            elif k == "VarDecl" and n.get("storageClass") == "extern":
                vars_.add(name)
            elif k in ("TypedefDecl", "RecordDecl", "EnumDecl", "EnumConstantDecl"):
                types.add(name)
        used = [l.split("\t")[0] for l in open(os.path.join(uses_dir, pkg + ".txt"), encoding="utf-8").read().split("\n") if l]
        rows = {}
        for name in used:
            if name in funcs:
                rows[name] = (name, "function", funcs[name][0], "", funcs[name][1])
            elif name in vars_:
                rows[name] = (name, "variable", "", "", "")
            elif name in macros:
                rows[name] = (name, "macro", "", "", "")
            elif name in types:
                rows[name] = (name, "type", "", "", "")
            else:
                rows[name] = (name, "foreign", "", "", "")
        for name in used:
            if rows[name][1] != "macro":
                continue
            seen, todo = set(), [name]
            while todo:
                cur = todo.pop()
                if cur in seen:
                    continue
                seen.add(cur)
                for tok in re.findall(r"[A-Za-z_]\w*", macros.get(cur, "")):
                    if tok in macros:
                        todo.append(tok)
                    elif tok in funcs and tok in ours and tok not in rows:
                        rows[tok] = (tok, "function", funcs[tok][0], "macro " + name, funcs[tok][1])
        with open(os.path.join(out_dir, pkg + ".tsv"), "w") as fh:
            for name in sorted(rows):
                fh.write("\t".join(rows[name]) + "\n")
        os.remove(tupath)

if __name__ == "__main__":
    if len(sys.argv) != 6:
        sys.exit(__doc__)
    main(*sys.argv[1:])
