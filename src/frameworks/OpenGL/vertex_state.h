// Copyright (C) 2027 Lubos Dolezel
#ifndef VERTEX_STATE_H
#define VERTEX_STATE_H

#include <OpenGL/gl.h>

struct vertex_group;
struct vertex_state;
struct vertex_snapshot;

struct vertex_group *vertex_group_retain(struct vertex_group *shared);
void vertex_group_release(struct vertex_group *group);
struct vertex_state *vertex_state_create(struct vertex_group *group);
void vertex_state_destroy(struct vertex_state *state);

int vertex_gen(struct vertex_group *group, GLsizei count, GLuint *names);
GLboolean vertex_exists(struct vertex_group *group, GLuint name);
int vertex_bind(struct vertex_state *state, GLuint name);
void vertex_delete(struct vertex_group *group, struct vertex_state *state, GLsizei count, const GLuint *names);
GLuint vertex_binding(const struct vertex_state *state);

GLenum vertex_pointer(struct vertex_state *state, GLenum array, GLint size, GLenum type, GLsizei stride,
                    const void *pointer);
GLenum vertex_attrib_pointer(struct vertex_state *state, GLuint index, GLint size, GLenum type, GLboolean normalized,
                           GLsizei stride, const void *pointer, GLboolean integer);
void vertex_enable(struct vertex_state *state, GLenum array, GLboolean enable);
void vertex_attrib_enable(struct vertex_state *state, GLuint index, GLboolean enable);
void vertex_client_texture(struct vertex_state *state, GLenum texture);
void vertex_interleaved(struct vertex_state *state, GLenum format, GLsizei stride, const void *pointer);
void vertex_bind_buffer(struct vertex_state *state, GLenum target, GLuint buffer);
void vertex_delete_buffers(struct vertex_group *group, struct vertex_state *state, GLsizei count, const GLuint *names);

struct vertex_snapshot *vertex_save(struct vertex_state *state);
int vertex_restore(struct vertex_state *state, const struct vertex_snapshot *snapshot);
void vertex_snapshot_destroy(struct vertex_snapshot *snapshot);
void vertex_recapture(struct vertex_state *state);

struct vertex_element {
    const void *pointer;
    GLenum type;
    GLboolean enabled;
};

struct vertex_element vertex_get_element(const struct vertex_state *state);
void vertex_set_element(struct vertex_state *state, const struct vertex_element *element);
const void *vertex_element_offset(const struct vertex_element *element, GLint first);

#endif
