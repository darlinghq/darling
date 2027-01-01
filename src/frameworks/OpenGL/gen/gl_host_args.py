# Copyright (C) 2026 Lubos Dolezel
#
# How the framework passes arguments to a host GL function: shared by generate-gl-exports.py (gl_exports.c) and
# generate.py (gli_thunks.inc, the CGL dispatch table), which both call host functions through typed pointers.

# An arm64 host's library follows the AAPCS64, where every argument passed on the stack takes an 8-byte slot. Code
# compiled for the Apple arm64 ABI packs a 4-byte stack argument into 4 bytes, so the host would read the wrong words for
# a function with more than 8 integer arguments (glCopyImageSubData has 15, glBlitFramebuffer 10). There the integer
# arguments after the eighth are passed as 8-byte types. mldr's bridge to an x86_64 host's library takes the Apple
# layout, so GL_HOST_CALL (gl_exports.h) picks one of two calls at run time. wrapgen (src/libelfloader/wrapgen) does the
# same itself for four functions, glTexSubImage3D and glCompressedTexSubImage3D with their EXT and ARB names.
WRAPGEN_REPACKS = {'glTexSubImage3D', 'glTexSubImage3DEXT', 'glCompressedTexSubImage3D', 'glCompressedTexSubImage3DARB'}
FLOAT_TYPES = {'GLfloat', 'GLclampf', 'GLdouble', 'GLclampd'}
WIDE_TYPES = {'GLint64', 'GLuint64', 'GLint64EXT', 'GLuint64EXT', 'GLintptr', 'GLsizeiptr', 'GLintptrARB', 'GLsizeiptrARB',
              'GLsync', 'GLvdpauSurfaceNV'}
UNSIGNED_TYPES = {'GLenum', 'GLuint', 'GLbitfield', 'GLubyte', 'GLushort', 'GLboolean', 'GLhandleARB', 'GLsizei_unsigned'}

def host_call(ret, function, names, plist):
    # The call of a host function pointer. names: the function's names (with the host's for a dispatch slot)
    direct, args, used = [], [], 0
    for k, ty in enumerate(plist):
        base = ty.replace('const', '').strip()
        integer = '*' not in ty and base not in WIDE_TYPES and base not in FLOAT_TYPES
        wide = ('unsigned long' if base in UNSIGNED_TYPES else 'long') if integer and used >= 8 else None
        direct.append(wide or ty)
        args.append('(%s) a%d' % (wide, k) if wide else 'a%d' % k)
        used += base not in FLOAT_TYPES or '*' in ty
    bridged = '((%s (*)(%s)) %s)(%s)' % (ret, ', '.join(plist) or 'void', function,
                                         ', '.join('a%d' % k for k in range(len(plist))))
    if direct == list(plist) or any(n in WRAPGEN_REPACKS for n in names):
        return bridged
    return 'GL_HOST_CALL(((%s (*)(%s)) %s)(%s),\n        %s)' % (ret, ', '.join(direct), function, ', '.join(args), bridged)
