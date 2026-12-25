# Copyright (C) 2026 Lubos Dolezel
#
# How the framework passes arguments to a host GL function: shared by generate-gl-exports.py (gl_exports.c) and
# generate.py (gli_thunks.inc, the CGL dispatch table), which both call host functions through typed pointers.

# On an arm64 host the host library follows the AAPCS64, where every argument passed on the stack takes an 8-byte slot.
# Code compiled for the Apple arm64 ABI packs a 4-byte stack argument into 4 bytes, so the host would read the wrong
# words for a function with more than 8 integer arguments (glCopyImageSubData has 15, glBlitFramebuffer 10). There the
# integer arguments after the eighth are passed as GL_STACK_S(type) and GL_STACK_U(type), which gl_exports.h makes
# 8-byte types on an arm64 host only: on an x86_64 host, arm64 code reaches the host library through mldr's bridge,
# which takes the Apple layout, and on x86-64 and i386 the real types are right. wrapgen (src/libelfloader/wrapgen)
# repacks the stack arguments of four of them itself on an arm64 host, glTexSubImage3D and glCompressedTexSubImage3D
# with their EXT and ARB names, and those keep their real types.
WRAPGEN_REPACKS = {'glTexSubImage3D', 'glTexSubImage3DEXT', 'glCompressedTexSubImage3D', 'glCompressedTexSubImage3DARB'}
FLOAT_TYPES = {'GLfloat', 'GLclampf', 'GLdouble', 'GLclampd'}
WIDE_TYPES = {'GLint64', 'GLuint64', 'GLint64EXT', 'GLuint64EXT', 'GLintptr', 'GLsizeiptr', 'GLintptrARB', 'GLsizeiptrARB',
              'GLsync', 'GLvdpauSurfaceNV'}
UNSIGNED_TYPES = {'GLenum', 'GLuint', 'GLbitfield', 'GLubyte', 'GLushort', 'GLboolean', 'GLhandleARB', 'GLsizei_unsigned'}

def host_signature(names, plist):
    # names: the function's names (with the host's for a dispatch slot); returns (parameter types for the host
    # function pointer, argument expressions)
    types, args, used = [], [], 0
    if any(n in WRAPGEN_REPACKS for n in names):
        return list(plist), ['a%d' % k for k in range(len(plist))]
    for k, ty in enumerate(plist):
        base = ty.replace('const', '').strip()
        if '*' in ty or base in WIDE_TYPES:
            kind = 'ptr'
        elif base in FLOAT_TYPES:
            kind = 'fp'
        else:
            kind = 'int'
        if kind == 'fp':
            types.append(ty); args.append('a%d' % k)
            continue
        if kind == 'int' and used >= 8:
            wide = '%s(%s)' % ('GL_STACK_U' if base in UNSIGNED_TYPES else 'GL_STACK_S', ty)
            types.append(wide); args.append('(%s) a%d' % (wide, k))
        else:
            types.append(ty); args.append('a%d' % k)
        used += 1
    return types, args
