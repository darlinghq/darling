// Copyright (C) 2026 Lubos Dolezel
//
// What the generated gl* exports (gl_exports.c) share with OpenGL.c.
#ifndef GL_EXPORTS_H
#define GL_EXPORTS_H

#include <stdatomic.h>
#include <stddef.h>

// The wrapper of the host's libGL, which holds the real functions (OpenGL.framework re-exports
// it). Never the public libGL.dylib in the framework's Libraries directory: that library
// re-exports this framework, so a lookup there would end in the framework's own entry points.
#define GL_HOST_LIBRARY "/usr/lib/native/libGL.dylib"

// The integer arguments after the eighth of a host GL function go on the stack. An arm64 host's libGL reads each from an
// 8-byte slot, where the Apple arm64 convention packs 4-byte ones: `direct` is the call that passes them as 8-byte
// types. `bridged` passes the real types, for mldr's bridge to an x86_64 host's libGL and for all other code
// (gen/gl_host_args.py).
#ifdef __arm64__
#include <elfcalls.h>
#define GL_HOST_CALL(direct, bridged) (elfcalls_bridged() ? (bridged) : (direct))
#else
#define GL_HOST_CALL(direct, bridged) (bridged)
#endif

// The context whose host binding the calling thread holds, or NULL. Only the
// thread itself changes it (when it binds, or gives its binding up).
extern __thread void *gl_tls_bound;
#define GL_BOUND_HERE() (gl_tls_bound != NULL)

// gl_acquire_binding returns 2 when the binding was taken for a single call
// (the thread is not inside CGLLockContext on a context other threads use):
// the caller gives it up again after the call with gl_release_transient, so a
// thread that goes on to wait somewhere never keeps the others from the context.
void gl_release_transient(void);

// glViewport of a thread that did not get the binding (see OpenGL.c).
void gl_defer_viewport(int x, int y, int width, int height);

// Makes the calling thread hold the host binding of its current context (the
// binding may have been given to another thread, or released). Returns 0 when
// the thread has no current context or could not get the binding: the call
// then does nothing, as OpenGL calls without a context do on macOS.
int gl_acquire_binding(void);  // 0: no binding, 1: held, 2: held for this call only

// The entry points of gen/generate-gl-trampolines.py: the host function of
// index, after the calling thread was given the binding of its current context
// (kept, as no call is left to give it up after).
void *gl_trampoline_target(unsigned index);
extern const char *const gl_trampoline_names[];
extern void *gl_trampoline_functions[];

extern void *gl_real_functions[];
void *gl_resolve_real(unsigned index);
#define GL_REAL(index) (gl_real_functions[index] != NULL ? gl_real_functions[index] : gl_resolve_real(index))

// What the draw calls (gen/draw-names.txt) have to do besides drawing. Nothing until one of the bits is set.
enum {
    GL_NOTE_WINDOWS = 1,   // a single-buffered context or a texture of a window's surface exists: note what is drawn
    GL_NOTE_COMBINE3 = 2,  // a texture environment mode that the host lacks was set (texture_combine3.c)
};
extern atomic_int gl_note_draws;

enum gl_draw_kind {
    GL_DRAWS_OTHER,       // no primitives: glClear, glBlitFramebuffer
    GL_DRAWS_PRIMITIVES,
    GL_DRAWS_BEGIN,       // glBegin
    GL_DRAWS_END,         // glEnd
};
void gl_before_draw(int notes, enum gl_draw_kind kind);
void gl_after_draw(int notes, enum gl_draw_kind kind);
#define GL_BEFORE_DRAW(kind) \
    int notes = atomic_load_explicit(&gl_note_draws, memory_order_relaxed); \
    if (__builtin_expect(notes, 0)) \
        gl_before_draw(notes, kind)
#define GL_AFTER_DRAW(kind) \
    if (__builtin_expect(notes, 0)) \
        gl_after_draw(notes, kind)

// What a call changes of the state that texture_combine3.c mirrors (state_change() in gen/gl_host_args.py)
enum gl_state_change {
    GL_CHANGES_ACTIVE_UNIT, GL_CHANGES_ENABLE, GL_CHANGES_DISABLE, GL_CHANGES_TEXTURES, GL_CHANGES_BINDINGS,
    GL_CHANGES_ALL,
};
void combine3_changed(enum gl_state_change change, unsigned value);
#define GL_CHANGED(change, value) \
    if (__builtin_expect(atomic_load_explicit(&gl_note_draws, memory_order_relaxed) & GL_NOTE_COMBINE3, 0)) \
        combine3_changed(change, value)

#endif
