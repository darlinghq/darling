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
import re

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


# What a draw call has to do besides drawing depends on this (gl_exports.h).
def draw_kind(name):
    if name in ('glBegin', 'glEnd'):
        return 'GL_DRAWS_BEGIN' if name == 'glBegin' else 'GL_DRAWS_END'
    if re.match(r'glClear|glBlit|glAccum', name):
        return 'GL_DRAWS_OTHER'
    return 'GL_DRAWS_PRIMITIVES'


# What the call changes of the state that texture_combine3.c mirrors, and the argument that says more, or None.
def state_change(name):
    base = re.sub(r'(ARB|EXT|NV|APPLE|SGIS)$', '', name)
    if base in ('glEnable', 'glDisable', 'glActiveTexture'):
        return {'glEnable': 'GL_CHANGES_ENABLE', 'glDisable': 'GL_CHANGES_DISABLE'}.get(base, 'GL_CHANGES_ACTIVE_UNIT'), 'a0'
    if base in ('glPopAttrib', 'glCallList', 'glCallLists', 'glNewList', 'glEndList', 'glBindMultiTexture') or \
            re.match(r'gl(En|Dis)able(i|Indexed)$|glMultiTex(Env|Parameter|Image|SubImage)|glCopyMultiTex|glCompressedMultiTex', base):
        return 'GL_CHANGES_ALL', '0'
    if base in ('glUseProgram', 'glUseProgramObject', 'glBindProgram') or re.match(r'gl(Fog|LightModel)[if]v?$', base):
        return 'GL_CHANGES_BINDINGS', '0'
    if base in ('glBindTexture', 'glBindTextures', 'glDeleteTextures', 'glBindTextureUnit') or \
            re.match(r'gl(Copy|Compressed)?Tex(ture)?(Image|Parameter|Storage)', base):
        return 'GL_CHANGES_TEXTURES', '0'
    return None


OVERRIDE_ALIASES = {
    'glBindBufferARB': 'glBindBuffer',
    'glClientActiveTextureARB': 'glClientActiveTexture',
    'glCompressedTexSubImage2DARB': 'glCompressedTexSubImage2D',
    'glGetCompressedTexImageARB': 'glGetCompressedTexImage',
    'glGetPointervEXT': 'glGetPointerv',
    'glGetBufferParameterivARB': 'glGetBufferParameteriv',
    'glMapBufferARB': 'glMapBuffer',
    'glDeleteBuffersARB': 'glDeleteBuffers',
    'glDisableVertexAttribArrayARB': 'glDisableVertexAttribArray',
    'glEnableVertexAttribArrayARB': 'glEnableVertexAttribArray',
    'glFogCoordPointerEXT': 'glFogCoordPointer',
    'glSecondaryColorPointerEXT': 'glSecondaryColorPointer',
    'glVertexAttribIPointerEXT': 'glVertexAttribIPointer',
    'glVertexAttribPointerARB': 'glVertexAttribPointer',
}
