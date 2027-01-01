// Copyright (C) 2026 Lubos Dolezel
//
// GL_ATI_texture_env_combine3 on a host driver without it (see texture_combine3.c).
#ifndef TEXTURE_COMBINE3_H
#define TEXTURE_COMBINE3_H

#include "gl_exports.h"
#include <OpenGL/gl.h>

struct combine3_state;

// OpenGL.c: the host's function behind a name, and what the texture combiner code needs to know of the current context.
void *_CGLHostFunction(const char *name);
// The state of the current context if its driver needs the modes from here, else NULL.
struct combine3_state *_CGLCurrentCombine3(void);

// Whether the modes can be provided on a driver with this extension list.
int combine3_possible(const char *host_extensions);
struct combine3_state *combine3_create(void);
// Around a call that draws primitives, once GL_NOTE_COMBINE3 is set. begins: the call is glBegin; ends: it is glEnd.
void combine3_before_primitives(int begins);
void combine3_after_primitives(int ends);
// What a call changed of the state that decides about the fragment program (gl_exports.h). value: its argument.
void combine3_changed(enum gl_state_change change, GLenum value);
// Deletes the programs. The context the state belongs to is current.
void combine3_delete_programs(struct combine3_state *state);

#endif
