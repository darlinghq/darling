#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# emu_dlsym32_gl_be_gen.py <emu_dlsym32_gl_sigs.c> <GL/gl.h> <GL/glext.h> <GL/glu.h> <output .inc>
#
# Describes, for a big-endian guest, what the pointer arguments of the GL functions of the signature table
# (emu_dlsym32_gl_sigs.c) point to: the size of their elements (the bytes that are swapped), whether the function
# reads or writes them, and how many there are. The element types and constness come from the prototypes of the GL
# headers, the lengths from the GL specification's naming conventions (glColor3fv: 3; glUniform4fv: 4 per count;
# glGenTextures: n) and from the rules below. The output is checked in; run this when the signature table changes.
import re, sys

SIZES = {"GLbyte": 1, "GLubyte": 1, "GLchar": 1, "GLcharARB": 1, "GLboolean": 1, "char": 1, "void": 0, "GLvoid": 0,
         "GLshort": 2, "GLushort": 2, "GLhalf": 2, "GLhalfNV": 2,
         "GLint": 4, "GLuint": 4, "GLfloat": 4, "GLenum": 4, "GLsizei": 4, "GLbitfield": 4, "GLclampf": 4,
         "GLfixed": 4, "GLhandleARB": 4,
         "GLdouble": 8, "GLclampd": 8, "GLint64": 8, "GLuint64": 8, "GLint64EXT": 8, "GLuint64EXT": 8}

# pixel data: GL converts it itself (GL_PACK_SWAP_BYTES and GL_UNPACK_SWAP_BYTES, emu_dlsym32_gl_be.c)
PIXELS = re.compile(r"^gl(Get)?(Compressed)?(Tex|Texture)(Sub)?Image[123]D|^glDrawPixels$|^glReadPixels$|"
                    r"^glGetTexImage$|^glGetCompressedTexImage$|^gl(Get)?(ColorTable|ColorSubTable|ConvolutionFilter[12]D|"
                    r"ConvolutionFilter|SeparableFilter2D|SeparableFilter|Histogram|Minmax)$|^glBitmap$|^gl(Get)?PolygonStipple$")
# untyped memory GL copies: its layout is only known when it is used (vertex data in buffer objects is not converted)
UNTYPED = re.compile(r"^gl(Get)?Buffer(Sub)?Data(ARB)?$")

def parse_protos(paths):
    protos = {}
    for path in paths:
        text = open(path).read()
        for m in re.finditer(r"GLAPI\s+([^;]*?)\s*(?:GL)?APIENTRY\s+(glu?\w+)\s*\(([^)]*)\)\s*;", text, re.S):
            params = [p.strip() for p in " ".join(m.group(3).split()).split(",")]
            if params == ["void"]:
                params = []
            protos.setdefault(m.group(2), params)
    return protos

def param_info(p):
    bracket = re.search(r"\[(\d+)\]", p)
    p = re.sub(r"\[\d*\]", "", p)
    stars = p.count("*") + (1 if bracket else 0)
    const = p.startswith("const") or "const " in p.split("*")[0]
    words = re.findall(r"\w+", p)
    name = words[-1] if stars else (words[-1] if len(words) > 1 else "")
    base = [w for w in words[:-1] if w != "const"] if len(words) > 1 else words
    base = base[-1] if base else "void"
    return stars, const, base, name, int(bracket.group(1)) if bracket else 0

def rule_for(fn, params, i):
    # an ARB or EXT function follows the rules of the function it became
    fn = re.sub(r"(ARB|EXT)$", "", fn)
    stars, const, base, name, _ = param_info(params[i])
    names = [param_info(p)[3] for p in params]
    dim = param_info(params[i])[4]
    if stars > 1:
        return ("SPECIAL", 0, 0, 0)
    size = SIZES.get(base)
    if size is None:
        return ("UNKNOWN", 0, 0, base)
    d = "IN" if const else "OUT"
    if size == 0:
        # ARB_vertex_program and ARB_fragment_program: the program is ASCII text
        if fn in ("glProgramString", "glGetProgramString"):
            return ("PASS", 0, d, 0)
        if PIXELS.search(fn) or UNTYPED.search(fn) or re.match(r"^glu(Build|Scale)", fn):
            return ("PASS", 0, d, 0)
        return ("SPECIAL", 0, d, 0)
    if size == 1:
        return ("PASS", 1, d, 0)
    if dim:
        return ("CONST", size, d, dim)
    if fn in ("glFeedbackBuffer", "glSelectBuffer", "glMultiDrawArrays"):
        return ("SPECIAL", size, d, 0)
    if fn in ("glMap1f", "glMap1d", "glMap2f", "glMap2d"):
        return ("MAP%s" % fn[5], size, d, 0)
    if fn.startswith("glRect"):
        return ("CONST", size, d, 2)
    if fn.startswith("gluUnProject") or fn.startswith("gluProject") or fn == "gluPickMatrix":
        if fn == "gluPickMatrix":
            d = "IN"  # the viewport, which the prototype does not declare const
        return ("CONST", size, d, {"model": 16, "proj": 16, "view": 4, "viewport": 4}.get(name, 1))
    m = re.match(r"^gl(Program)?Uniform([1-4])(f|i|ui|d|i64|ui64)v", fn)
    if m:
        return ("ARG", size, d, (names.index("count"), int(m.group(2))))
    m = re.match(r"^gl(Program)?UniformMatrix([234])(x([234]))?(f|d)v", fn)
    if m:
        r = int(m.group(2)); c = int(m.group(4) or r)
        return ("ARG", size, d, (names.index("count"), r * c))
    if re.match(r"^gl(Load|Mult)(Transpose)?Matrix[fd]", fn):
        return ("CONST", size, d, 16)
    if re.match(r"^glGetProgram(Env|Local)Parameter[fd]v$", fn):
        return ("CONST", size, d, 4)
    if fn in ("glClipPlane", "glGetClipPlane"):
        return ("CONST", size, d, 4)
    if re.match(r"^gl(Clear)?Buffer|^glClearBuffer", fn) or fn.startswith("glClearBuffer"):
        return ("UPTO", size, d, 4)
    m = re.search(r"([1-4])N?(b|s|i|f|d|ub|us|ui|x|h)v(ARB|EXT|NV)?$", fn)
    if m and len(params) - 1 == i:
        return ("CONST", size, d, int(m.group(1)))
    m = re.search(r"P([1-4])uiv$", fn)
    if m:
        return ("CONST", size, d, 1)
    if fn.startswith("glFogCoord") and fn.endswith("v"):
        return ("CONST", size, d, 1)
    if fn.startswith("glIndex") and fn.endswith("v"):
        return ("CONST", size, d, 1)
    if fn.startswith("glPixelMap"):
        return ("ARG", size, d, (names.index("mapsize"), 1))
    for cn in ("n", "count", "drawcount", "maxCount", "numAttachments"):
        if cn in names and names.index(cn) < i and not fn.startswith("glGet"):
            return ("ARG", size, d, (names.index(cn), 1))
    if fn.startswith("glGet") and not const:
        return ("QUERY", size, d, 0)
    if const and ("pname" in names or "param" in name or "params" in name):
        return ("UPTO", size, d, 16)
    return ("UNKNOWN", size, d, name)

def main(sigs_c, gl_h, glext_h, glu_h, out):
    sigs = re.findall(r"\{ \"(gl\w+)\", \"([^\"]+)\" \}", open(sigs_c).read())
    protos = parse_protos([gl_h, glext_h, glu_h])
    rows, unknown, special = [], [], []
    for fn, sig in sorted(sigs):
        args = sig[2:]
        if "p" not in args:
            continue
        params = protos.get(fn)
        if params is None or len(params) != len(args):
            unknown.append((fn, "no prototype"))
            continue
        ptrs = []
        for i, c in enumerate(args):
            if c != "p":
                continue
            r = rule_for(fn, params, i)
            if r[0] == "UNKNOWN":
                unknown.append((fn, params[i]))
            ptrs.append((i,) + r)
        if any(r[1] == "SPECIAL" for r in ptrs):
            special.append(fn)
            continue
        rows.append((fn, ptrs))
    for fn, why in unknown:
        print("unresolved:", fn, why, file=sys.stderr)
    print("handled by hand (emu_dlsym32_gl_be.c):", " ".join(special), file=sys.stderr)
    with open(out, "w") as f:
        f.write("/* Generated by emu_dlsym32_gl_be_gen.py from emu_dlsym32_gl_sigs.c and the GL headers. Do not edit. */\n")
        for fn, ptrs in rows:
            cells = []
            for (i, rule, size, d, extra) in ptrs:
                a = b = 0
                if rule == "ARG":
                    a, b = extra
                elif rule in ("CONST", "UPTO"):
                    b = extra
                cells.append("GL_BE_P(%d, %s, %d, %s, %d, %d)" % (i, rule, size or 0, d or "IN", a, b))
            f.write("GL_BE_FN(%s, %s)\n" % (fn, ", ".join(cells)))

main(*sys.argv[1:])
