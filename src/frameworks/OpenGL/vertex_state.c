// Copyright (C) 2027 Lubos Dolezel
//
// The array objects of GL_APPLE_vertex_array_object. The host's own array objects cannot hold arrays in client memory,
// so the host stays at its default object and binding one of ours sets the host's arrays, as far as they differ.
//
// - group: the objects, shared by the contexts of a share group; its lock guards them and every context's state below.
// - zero: the arrays of object 0, which each context has for itself.
// - applied: what the host has now. Another context may change the bound object; that is seen at the next bind.
// - stale: the host still holds an array of a buffer whose name was deleted in another context.
//
// None of it exists before a context binds its first object.
#define GL_GLEXT_PROTOTYPES 1
#include "vertex_state.h"
#include <OpenGL/glext.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void *_CGLHostFunction(const char *name);

#define HOST_FUNCTIONS(X) \
    X(glGetString) X(glGetIntegerv) X(glGetPointerv) X(glIsEnabled) \
    X(glGetVertexAttribiv) X(glGetVertexAttribPointerv) X(glClientActiveTexture) X(glBindBuffer) \
    X(glVertexPointer) X(glNormalPointer) X(glColorPointer) X(glIndexPointer) X(glEdgeFlagPointer) \
    X(glSecondaryColorPointer) X(glFogCoordPointer) X(glTexCoordPointer) X(glVertexAttribPointer) \
    X(glVertexAttribIPointer) X(glEnableClientState) X(glDisableClientState) \
    X(glEnableVertexAttribArray) X(glDisableVertexAttribArray)

#define DECLARE(name) static __typeof__(name) *host_##name;
HOST_FUNCTIONS(DECLARE)
#undef DECLARE

static void load_host(void) {
#define LOAD(name) host_##name = (__typeof__(host_##name)) _CGLHostFunction(#name);
    HOST_FUNCTIONS(LOAD)
#undef LOAD
}

enum array_slot { VERTEX, NORMAL, COLOR, INDEX, EDGE, SECONDARY, FOG, TEXCOORD, ATTRIB };

static const struct {
    GLenum cap, size, type, stride, pointer, buffer;
    GLint initial_size;
} fixed[] = {
    { GL_VERTEX_ARRAY, GL_VERTEX_ARRAY_SIZE, GL_VERTEX_ARRAY_TYPE, GL_VERTEX_ARRAY_STRIDE,
      GL_VERTEX_ARRAY_POINTER, GL_VERTEX_ARRAY_BUFFER_BINDING, 4 },
    { GL_NORMAL_ARRAY, 0, GL_NORMAL_ARRAY_TYPE, GL_NORMAL_ARRAY_STRIDE,
      GL_NORMAL_ARRAY_POINTER, GL_NORMAL_ARRAY_BUFFER_BINDING, 3 },
    { GL_COLOR_ARRAY, GL_COLOR_ARRAY_SIZE, GL_COLOR_ARRAY_TYPE, GL_COLOR_ARRAY_STRIDE,
      GL_COLOR_ARRAY_POINTER, GL_COLOR_ARRAY_BUFFER_BINDING, 4 },
    { GL_INDEX_ARRAY, 0, GL_INDEX_ARRAY_TYPE, GL_INDEX_ARRAY_STRIDE,
      GL_INDEX_ARRAY_POINTER, GL_INDEX_ARRAY_BUFFER_BINDING, 1 },
    { GL_EDGE_FLAG_ARRAY, 0, 0, GL_EDGE_FLAG_ARRAY_STRIDE,
      GL_EDGE_FLAG_ARRAY_POINTER, GL_EDGE_FLAG_ARRAY_BUFFER_BINDING, 1 },
    { GL_SECONDARY_COLOR_ARRAY, GL_SECONDARY_COLOR_ARRAY_SIZE, GL_SECONDARY_COLOR_ARRAY_TYPE,
      GL_SECONDARY_COLOR_ARRAY_STRIDE, GL_SECONDARY_COLOR_ARRAY_POINTER, GL_SECONDARY_COLOR_ARRAY_BUFFER_BINDING, 3 },
    { GL_FOG_COORD_ARRAY, 0, GL_FOG_COORD_ARRAY_TYPE, GL_FOG_COORD_ARRAY_STRIDE,
      GL_FOG_COORD_ARRAY_POINTER, GL_FOG_COORD_ARRAY_BUFFER_BINDING, 1 },
    { GL_TEXTURE_COORD_ARRAY, GL_TEXTURE_COORD_ARRAY_SIZE, GL_TEXTURE_COORD_ARRAY_TYPE,
      GL_TEXTURE_COORD_ARRAY_STRIDE, GL_TEXTURE_COORD_ARRAY_POINTER, GL_TEXTURE_COORD_ARRAY_BUFFER_BINDING, 4 },
};

struct vertex_array {
    const void *pointer;
    GLuint buffer;
    GLint size, stride;
    GLenum type;
    GLboolean enabled, normalized, integer, stale;
};

struct vertex_values {
    GLint textures, attribs;
    GLuint elements;
    struct vertex_element element;
    struct vertex_array arrays[];
};

struct vertex_object {
    struct vertex_object *next;
    GLuint name;
    unsigned references;
    GLboolean named;
    struct vertex_values *values;
};

struct vertex_group {
    pthread_mutex_t lock;
    unsigned references;
    GLuint next_name;
    struct vertex_object *objects;
    struct vertex_state *contexts;
};

struct vertex_state {
    struct vertex_group *group;
    struct vertex_state *next;
    struct vertex_object *bound;
    struct vertex_values *zero, *applied;
    struct vertex_snapshot *snapshots;
    GLuint array_buffer;
    GLenum client_texture;
    GLboolean array_buffer_deleted, element_buffer_deleted;
    GLboolean integer_attribs, packed_attribs, packed_float_attribs, half_attribs, fixed_attribs, bgra_attribs;
};

struct vertex_snapshot {
    struct vertex_snapshot *next;
    struct vertex_state *state;
    struct vertex_values *values;
    GLuint name, array_buffer;
    GLenum client_texture;
};

static size_t array_count(const struct vertex_values *values) {
    return (size_t) TEXCOORD + values->textures + values->attribs;
}

static struct vertex_values *values_create(GLint textures, GLint attribs) {
    size_t count = (size_t) TEXCOORD + textures + attribs;
    if (count > (SIZE_MAX - sizeof(struct vertex_values)) / sizeof(struct vertex_array))
        return NULL;
    struct vertex_values *values = calloc(1, sizeof(*values) + count * sizeof(*values->arrays));
    if (values) {
        values->element.type = GL_UNSIGNED_INT;
        values->textures = textures;
        values->attribs = attribs;
        for (size_t i = 0; i < count; i++) {
            values->arrays[i].size = i < TEXCOORD ? fixed[i].initial_size : 4;
            values->arrays[i].type = GL_FLOAT;
        }
    }
    return values;
}

static void copy_values(struct vertex_values *to, const struct vertex_values *from) {
    GLint textures = to->textures < from->textures ? to->textures : from->textures;
    GLint attribs = to->attribs < from->attribs ? to->attribs : from->attribs;
    memcpy(to->arrays, from->arrays, (TEXCOORD + (size_t) textures) * sizeof(*to->arrays));
    memcpy(to->arrays + TEXCOORD + to->textures, from->arrays + TEXCOORD + from->textures,
           (size_t) attribs * sizeof(*to->arrays));
    to->elements = from->elements;
    to->element = from->element;
}

static struct vertex_values *current_values(const struct vertex_state *state) {
    return state->bound ? state->bound->values : state->zero;
}

struct vertex_group *vertex_group_retain(struct vertex_group *group) {
    if (group) {
        pthread_mutex_lock(&group->lock);
        group->references++;
        pthread_mutex_unlock(&group->lock);
        return group;
    }
    group = calloc(1, sizeof(*group));
    if (!group)
        return NULL;
    if (pthread_mutex_init(&group->lock, NULL) != 0) {
        free(group);
        return NULL;
    }
    group->references = 1;
    group->next_name = 1;
    return group;
}

void vertex_group_release(struct vertex_group *group) {
    pthread_mutex_lock(&group->lock);
    unsigned references = --group->references;
    pthread_mutex_unlock(&group->lock);
    if (references)
        return;
    while (group->objects) {
        struct vertex_object *object = group->objects;
        group->objects = object->next;
        free(object->values);
        free(object);
    }
    pthread_mutex_destroy(&group->lock);
    free(group);
}

static GLuint binding(GLenum name) {
    GLint value = 0;
    host_glGetIntegerv(name, &value);
    return (GLuint) value;
}

static void capture(struct vertex_state *state) {
    struct vertex_values *values = state->applied;
    state->array_buffer = binding(GL_ARRAY_BUFFER_BINDING);
    state->client_texture = binding(GL_CLIENT_ACTIVE_TEXTURE);
    values->elements = binding(GL_ELEMENT_ARRAY_BUFFER_BINDING);
    state->array_buffer_deleted = GL_FALSE;
    state->element_buffer_deleted = GL_FALSE;
    for (size_t i = 0; i < array_count(values); i++) {
        struct vertex_array *a = &values->arrays[i];
        void *pointer = NULL;
        a->stale = GL_FALSE;
        if (i < TEXCOORD + (size_t) values->textures) {
            unsigned slot = i < TEXCOORD ? i : TEXCOORD;
            if (slot == TEXCOORD)
                host_glClientActiveTexture(GL_TEXTURE0 + i - TEXCOORD);
            a->enabled = host_glIsEnabled(fixed[slot].cap);
            if (fixed[slot].size)
                host_glGetIntegerv(fixed[slot].size, &a->size);
            if (fixed[slot].type)
                a->type = binding(fixed[slot].type);
            host_glGetIntegerv(fixed[slot].stride, &a->stride);
            host_glGetPointerv(fixed[slot].pointer, &pointer);
            a->buffer = binding(fixed[slot].buffer);
        } else {
            GLuint index = i - TEXCOORD - values->textures;
            GLint flag = 0, buffer = 0, type = 0;
            host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &flag);
            a->enabled = flag != 0;
            host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &flag);
            a->normalized = flag != 0;
            if (state->integer_attribs) {
                host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_INTEGER, &flag);
                a->integer = flag != 0;
            }
            host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_SIZE, &a->size);
            host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
            a->type = type;
            host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &a->stride);
            host_glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &buffer);
            a->buffer = buffer;
            host_glGetVertexAttribPointerv(index, GL_VERTEX_ATTRIB_ARRAY_POINTER, &pointer);
        }
        a->pointer = pointer;
    }
    host_glClientActiveTexture(state->client_texture);
}

static int listed(const char *list, const char *name) {
    size_t length = strlen(name);
    if (list) {
        for (const char *p = list; (p = strstr(p, name)) != NULL; p += length) {
            if ((p == list || p[-1] == ' ') && (p[length] == ' ' || p[length] == '\0'))
                return 1;
        }
    }
    return 0;
}

struct vertex_state *vertex_state_create(struct vertex_group *group) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_host);
    struct vertex_state *state = calloc(1, sizeof(*state));
    if (!state)
        return NULL;
    const char *version = (const char *) host_glGetString(GL_VERSION);
    const char *extensions = (const char *) host_glGetString(GL_EXTENSIONS);
    int major = 0, minor = 0;
    if (version)
        sscanf(version, "%d.%d", &major, &minor);
    int gl_version = major * 10 + minor;
    state->integer_attribs = gl_version >= 30 || listed(extensions, "GL_EXT_gpu_shader4");
    state->bgra_attribs = gl_version >= 32 || listed(extensions, "GL_ARB_vertex_array_bgra")
        || listed(extensions, "GL_EXT_vertex_array_bgra");
    state->fixed_attribs = gl_version >= 41 || listed(extensions, "GL_ARB_ES2_compatibility");
    state->half_attribs = gl_version >= 30 || listed(extensions, "GL_ARB_half_float_vertex");
    state->packed_attribs = gl_version >= 33 || listed(extensions, "GL_ARB_vertex_type_2_10_10_10_rev");
    state->packed_float_attribs = gl_version >= 44 || listed(extensions, "GL_ARB_vertex_type_10f_11f_11f_rev");
    GLint textures = 0, attribs = 0;
    host_glGetIntegerv(GL_MAX_TEXTURE_COORDS, &textures);
    host_glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &attribs);
    state->zero = values_create(textures, attribs);
    state->applied = values_create(textures, attribs);
    if (!state->zero || !state->applied) {
        free(state->zero);
        free(state->applied);
        free(state);
        return NULL;
    }
    capture(state);
    copy_values(state->zero, state->applied);
    state->group = group;
    pthread_mutex_lock(&group->lock);
    state->next = group->contexts;
    group->contexts = state;
    pthread_mutex_unlock(&group->lock);
    return state;
}

static struct vertex_object *find_object(struct vertex_group *group, GLuint name) {
    for (struct vertex_object *object = group->objects; object; object = object->next)
        if (object->named && object->name == name)
            return object;
    return NULL;
}

static struct vertex_object *new_object(struct vertex_group *group, GLuint name) {
    struct vertex_object *object = calloc(1, sizeof(*object));
    if (object) {
        object->name = name;
        object->named = GL_TRUE;
        object->references = 1;
        object->next = group->objects;
        group->objects = object;
    }
    return object;
}

static void release_object(struct vertex_group *group, struct vertex_object *object) {
    if (!object || --object->references)
        return;
    struct vertex_object **link = &group->objects;
    while (*link != object)
        link = &(*link)->next;
    *link = object->next;
    free(object->values);
    free(object);
}

void vertex_recapture(struct vertex_state *state) {
    pthread_mutex_lock(&state->group->lock);
    release_object(state->group, state->bound);
    state->bound = NULL;
    capture(state);
    copy_values(state->zero, state->applied);
    pthread_mutex_unlock(&state->group->lock);
}

void vertex_state_destroy(struct vertex_state *state) {
    if (!state)
        return;
    while (state->snapshots)
        vertex_snapshot_destroy(state->snapshots);
    struct vertex_group *group = state->group;
    pthread_mutex_lock(&group->lock);
    struct vertex_state **link = &group->contexts;
    while (*link != state)
        link = &(*link)->next;
    *link = state->next;
    release_object(group, state->bound);
    pthread_mutex_unlock(&group->lock);
    free(state->zero);
    free(state->applied);
    free(state);
}

int vertex_gen(struct vertex_group *group, GLsizei count, GLuint *names) {
    pthread_mutex_lock(&group->lock);
    struct vertex_object *old_head = group->objects;
    GLuint next = group->next_name;
    for (GLsizei i = 0; i < count; i++) {
        while (!next || find_object(group, next))
            next++;
        if (!new_object(group, next++)) {
            while (group->objects != old_head)
                release_object(group, group->objects);
            pthread_mutex_unlock(&group->lock);
            return 0;
        }
    }
    group->next_name = next;
    struct vertex_object *object = group->objects;
    for (GLsizei i = count; i > 0; i--, object = object->next)
        names[i - 1] = object->name;
    pthread_mutex_unlock(&group->lock);
    return 1;
}

GLboolean vertex_exists(struct vertex_group *group, GLuint name) {
    pthread_mutex_lock(&group->lock);
    struct vertex_object *object = find_object(group, name);
    GLboolean exists = object && object->values;
    pthread_mutex_unlock(&group->lock);
    return exists;
}

static void replay_pointer(unsigned slot, GLuint index, const struct vertex_array *a) {
    switch (slot) {
    case VERTEX: host_glVertexPointer(a->size, a->type, a->stride, a->pointer); break;
    case NORMAL: host_glNormalPointer(a->type, a->stride, a->pointer); break;
    case COLOR: host_glColorPointer(a->size, a->type, a->stride, a->pointer); break;
    case INDEX: host_glIndexPointer(a->type, a->stride, a->pointer); break;
    case EDGE: host_glEdgeFlagPointer(a->stride, a->pointer); break;
    case SECONDARY: host_glSecondaryColorPointer(a->size, a->type, a->stride, a->pointer); break;
    case FOG: host_glFogCoordPointer(a->type, a->stride, a->pointer); break;
    case TEXCOORD: host_glTexCoordPointer(a->size, a->type, a->stride, a->pointer); break;
    case ATTRIB:
        if (a->integer)
            host_glVertexAttribIPointer(index, a->size, a->type, a->stride, a->pointer);
        else
            host_glVertexAttribPointer(index, a->size, a->type, a->normalized, a->stride, a->pointer);
        break;
    }
}

static void apply(struct vertex_state *state, const struct vertex_values *wanted) {
    struct vertex_values *applied = state->applied;
    applied->element = wanted->element;
    GLuint buffer = state->array_buffer;
    GLenum texture = state->client_texture;
    for (size_t i = 0; i < array_count(applied); i++) {
        GLuint index = i < TEXCOORD + (size_t) applied->textures ? 0 : i - TEXCOORD - applied->textures;
        unsigned slot = i < TEXCOORD ? i : i < TEXCOORD + (size_t) applied->textures ? TEXCOORD : ATTRIB;
        const struct vertex_array *a = &wanted->arrays[slot == ATTRIB ? TEXCOORD + wanted->textures + index : i];
        struct vertex_array *old = &applied->arrays[i];
        int pointer_differs = old->stale || a->pointer != old->pointer || a->buffer != old->buffer
            || a->size != old->size || a->type != old->type || a->stride != old->stride
            || a->normalized != old->normalized || a->integer != old->integer;
        if (!pointer_differs && a->enabled == old->enabled)
            continue;
        if (slot == TEXCOORD && texture != GL_TEXTURE0 + i - TEXCOORD) {
            texture = GL_TEXTURE0 + i - TEXCOORD;
            host_glClientActiveTexture(texture);
        }
        if (pointer_differs) {
            if (a->buffer != buffer) {
                buffer = a->buffer;
                host_glBindBuffer(GL_ARRAY_BUFFER, buffer);
            }
            replay_pointer(slot, index, a);
        }
        if (a->enabled != old->enabled) {
            if (slot == ATTRIB)
                (a->enabled ? host_glEnableVertexAttribArray : host_glDisableVertexAttribArray)(index);
            else
                (a->enabled ? host_glEnableClientState : host_glDisableClientState)(fixed[slot].cap);
        }
        *old = *a;
    }
    if (texture != state->client_texture)
        host_glClientActiveTexture(state->client_texture);
    if (buffer != state->array_buffer) {
        host_glBindBuffer(GL_ARRAY_BUFFER, state->array_buffer);
        state->array_buffer_deleted = GL_FALSE;
    }
    if (state->element_buffer_deleted || applied->elements != wanted->elements) {
        host_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wanted->elements);
        applied->elements = wanted->elements;
        state->element_buffer_deleted = GL_FALSE;
    }
}

static struct vertex_object *prepare_object(struct vertex_state *state, GLuint name) {
    struct vertex_group *group = state->group;
    struct vertex_object *object = find_object(group, name);
    int added = !object;
    if (added && !(object = new_object(group, name)))
        return NULL;
    struct vertex_values *previous = object->values;
    GLint textures = state->applied->textures, attribs = state->applied->attribs;
    if (previous && previous->textures >= textures && previous->attribs >= attribs)
        return object;
    if (previous) {
        if (previous->textures > textures)
            textures = previous->textures;
        if (previous->attribs > attribs)
            attribs = previous->attribs;
    }
    struct vertex_values *values = values_create(textures, attribs);
    if (!values) {
        if (added)
            release_object(group, object);
        return NULL;
    }
    if (previous) {
        copy_values(values, previous);
        free(previous);
    }
    object->values = values;
    return object;
}

static void select_object(struct vertex_state *state, struct vertex_object *object) {
    // Shared edits become visible in another context at its next bind, including a rebind of the same name.
    apply(state, object ? object->values : state->zero);
    if (object != state->bound) {
        if (object)
            object->references++;
        release_object(state->group, state->bound);
        state->bound = object;
    }
}

int vertex_bind(struct vertex_state *state, GLuint name) {
    pthread_mutex_lock(&state->group->lock);
    struct vertex_object *object = name ? prepare_object(state, name) : NULL;
    if (!name || object)
        select_object(state, object);
    pthread_mutex_unlock(&state->group->lock);
    return !name || object != NULL;
}

void vertex_delete(struct vertex_group *group, struct vertex_state *state, GLsizei count, const GLuint *names) {
    pthread_mutex_lock(&group->lock);
    for (GLsizei i = 0; i < count; i++) {
        struct vertex_object *object = find_object(group, names[i]);
        if (!object)
            continue;
        object->named = GL_FALSE;
        if (state && object == state->bound)
            select_object(state, NULL);
        release_object(group, object);
    }
    pthread_mutex_unlock(&group->lock);
}

GLuint vertex_binding(const struct vertex_state *state) {
    return state && state->bound ? state->bound->name : 0;
}

static unsigned fixed_slot(GLenum array) {
    for (unsigned i = 0; i <= TEXCOORD; i++)
        if (fixed[i].cap == array)
            return i;
    return ATTRIB;
}

static struct vertex_array *array_at(struct vertex_values *values, unsigned slot, GLuint index) {
    return &values->arrays[slot == ATTRIB ? TEXCOORD + values->textures + index : slot + index];
}

static void set_pointer(struct vertex_state *state, unsigned slot, GLuint index, GLint size, GLenum type,
                        GLsizei stride, const void *pointer, GLboolean normalized, GLboolean integer) {
    struct vertex_array *applied = array_at(state->applied, slot, index);
    struct vertex_array *wanted = array_at(current_values(state), slot, index);
    struct vertex_array a = { pointer, state->array_buffer, size, stride, type, 0, normalized, integer, 0 };
    a.enabled = applied->enabled;
    a.stale = state->array_buffer_deleted;
    *applied = a;
    a.enabled = wanted->enabled;
    a.stale = GL_FALSE;
    *wanted = a;
}

static GLenum fixed_pointer_error(const struct vertex_state *state, unsigned slot, GLint size, GLenum type) {
    int float_type = type == GL_FLOAT || type == GL_DOUBLE;
    int half = state->half_attribs && type == GL_HALF_FLOAT;
    int short_int = type == GL_SHORT || type == GL_INT;
    int signed_type = type == GL_BYTE || short_int;
    int unsigned_type = type == GL_UNSIGNED_BYTE || type == GL_UNSIGNED_SHORT || type == GL_UNSIGNED_INT;
    int packed = state->packed_attribs && (type == GL_INT_2_10_10_10_REV || type == GL_UNSIGNED_INT_2_10_10_10_REV);
    int valid;
    switch (slot) {
    case VERTEX:
    case TEXCOORD:
        if (size < (slot == VERTEX ? 2 : 1) || size > 4)
            return GL_INVALID_VALUE;
        valid = short_int || float_type || half || packed;
        break;
    case NORMAL: valid = signed_type || float_type || half || packed; break;
    case COLOR:
    case SECONDARY:
        if (size == GL_BGRA && state->bgra_attribs) {
            if (type != GL_UNSIGNED_BYTE && !packed)
                return GL_INVALID_OPERATION;
        } else if (size != 3 && (size != 4 || slot == SECONDARY)) {
            return GL_INVALID_VALUE;
        }
        valid = signed_type || unsigned_type || float_type || half || packed;
        break;
    case INDEX: valid = type == GL_UNSIGNED_BYTE || short_int || float_type; break;
    case EDGE: valid = 1; break;
    case FOG: valid = float_type || half; break;
    default: valid = 0; break;
    }
    if (!valid)
        return GL_INVALID_ENUM;
    if (packed && size != 4 && size != GL_BGRA)
        return GL_INVALID_OPERATION;
    return GL_NO_ERROR;
}

GLenum vertex_pointer(struct vertex_state *state, GLenum array, GLint size, GLenum type, GLsizei stride,
                      const void *pointer) {
    unsigned slot = fixed_slot(array);
    if (stride < 0)
        return GL_INVALID_VALUE;
    GLenum error = fixed_pointer_error(state, slot, size, type);
    if (error)
        return error;
    GLuint index = slot == TEXCOORD ? state->client_texture - GL_TEXTURE0 : 0;
    if (slot == TEXCOORD && index >= (GLuint) state->applied->textures)
        return GL_INVALID_OPERATION;
    pthread_mutex_lock(&state->group->lock);
    set_pointer(state, slot, index, fixed[slot].size ? size : fixed[slot].initial_size,
                fixed[slot].type ? type : GL_FLOAT, stride, pointer, GL_FALSE, GL_FALSE);
    pthread_mutex_unlock(&state->group->lock);
    return GL_NO_ERROR;
}

GLenum vertex_attrib_pointer(struct vertex_state *state, GLuint index, GLint size, GLenum type, GLboolean normalized,
                             GLsizei stride, const void *pointer, GLboolean integer) {
    if (index >= (GLuint) state->applied->attribs || stride < 0)
        return GL_INVALID_VALUE;
    int int_type = type >= GL_BYTE && type <= GL_UNSIGNED_INT;
    int packed = state->packed_attribs && (type == GL_INT_2_10_10_10_REV || type == GL_UNSIGNED_INT_2_10_10_10_REV);
    int packed_float = state->packed_float_attribs && type == GL_UNSIGNED_INT_10F_11F_11F_REV;
    if (integer) {
        if (!state->integer_attribs)
            return GL_INVALID_OPERATION;
        if (!int_type)
            return GL_INVALID_ENUM;
        if (size < 1 || size > 4)
            return GL_INVALID_VALUE;
    } else {
        if (size == GL_BGRA && state->bgra_attribs) {
            if (!normalized || (type != GL_UNSIGNED_BYTE && !packed))
                return GL_INVALID_OPERATION;
        } else if (size < 1 || size > 4) {
            return GL_INVALID_VALUE;
        } else if ((packed && size != 4) || (packed_float && size != 3)) {
            return GL_INVALID_OPERATION;
        }
        if (!int_type && type != GL_FLOAT && type != GL_DOUBLE && !(state->fixed_attribs && type == GL_FIXED) &&
            !(state->half_attribs && type == GL_HALF_FLOAT) && !packed && !packed_float)
            return GL_INVALID_ENUM;
    }
    pthread_mutex_lock(&state->group->lock);
    set_pointer(state, ATTRIB, index, size, type, stride, pointer, !integer && normalized, integer);
    pthread_mutex_unlock(&state->group->lock);
    return GL_NO_ERROR;
}

static void set_enable(struct vertex_state *state, unsigned slot, GLuint index, GLboolean enabled) {
    array_at(state->applied, slot, index)->enabled = enabled;
    array_at(current_values(state), slot, index)->enabled = enabled;
}

void vertex_enable(struct vertex_state *state, GLenum array, GLboolean enabled) {
    unsigned slot = fixed_slot(array);
    GLuint index = slot == TEXCOORD ? state->client_texture - GL_TEXTURE0 : 0;
    if (slot == ATTRIB || (slot == TEXCOORD && index >= (GLuint) state->applied->textures))
        return;
    pthread_mutex_lock(&state->group->lock);
    set_enable(state, slot, index, enabled);
    pthread_mutex_unlock(&state->group->lock);
}

void vertex_attrib_enable(struct vertex_state *state, GLuint index, GLboolean enabled) {
    if (index >= (GLuint) state->applied->attribs)
        return;
    pthread_mutex_lock(&state->group->lock);
    set_enable(state, ATTRIB, index, enabled);
    pthread_mutex_unlock(&state->group->lock);
}

void vertex_client_texture(struct vertex_state *state, GLenum texture) {
    if (texture - GL_TEXTURE0 < (GLuint) state->applied->textures)
        state->client_texture = texture;
}

void vertex_interleaved(struct vertex_state *state, GLenum format, GLsizei stride, const void *pointer) {
    static const struct {
        unsigned texture, color, normal, vertex;
        GLenum color_type;
    } layouts[] = {
        { 0, 0, 0, 2, GL_FLOAT }, { 0, 0, 0, 3, GL_FLOAT },
        { 0, 4, 0, 2, GL_UNSIGNED_BYTE }, { 0, 4, 0, 3, GL_UNSIGNED_BYTE },
        { 0, 3, 0, 3, GL_FLOAT }, { 0, 0, 3, 3, GL_FLOAT }, { 0, 4, 3, 3, GL_FLOAT },
        { 2, 0, 0, 3, GL_FLOAT }, { 4, 0, 0, 4, GL_FLOAT },
        { 2, 4, 0, 3, GL_UNSIGNED_BYTE }, { 2, 3, 0, 3, GL_FLOAT },
        { 2, 0, 3, 3, GL_FLOAT }, { 2, 4, 3, 3, GL_FLOAT }, { 4, 4, 3, 4, GL_FLOAT },
    };
    unsigned layout = format - GL_V2F;
    if (layout >= sizeof(layouts) / sizeof(*layouts) || stride < 0)
        return;
    unsigned tex = layouts[layout].texture, color = layouts[layout].color, normal = layouts[layout].normal;
    unsigned position = layouts[layout].vertex;
    GLenum color_type = layouts[layout].color_type;
    unsigned color_offset = tex * sizeof(GLfloat);
    unsigned normal_offset = color_offset + color * (color_type == GL_FLOAT ? sizeof(GLfloat) : sizeof(GLubyte));
    unsigned position_offset = normal_offset + normal * sizeof(GLfloat);
    if (!stride)
        stride = position_offset + position * sizeof(GLfloat);
    GLuint unit = state->client_texture - GL_TEXTURE0;
    pthread_mutex_lock(&state->group->lock);
    set_enable(state, EDGE, 0, GL_FALSE);
    set_enable(state, INDEX, 0, GL_FALSE);
    set_enable(state, VERTEX, 0, GL_TRUE);
    set_enable(state, TEXCOORD, unit, tex != 0);
    set_enable(state, COLOR, 0, color != 0);
    set_enable(state, NORMAL, 0, normal != 0);
    if (tex)
        set_pointer(state, TEXCOORD, unit, tex, GL_FLOAT, stride, pointer, GL_FALSE, GL_FALSE);
    if (color)
        set_pointer(state, COLOR, 0, color, color_type, stride,
                    (const void *) ((uintptr_t) pointer + color_offset), GL_FALSE, GL_FALSE);
    if (normal)
        set_pointer(state, NORMAL, 0, normal, GL_FLOAT, stride,
                    (const void *) ((uintptr_t) pointer + normal_offset), GL_FALSE, GL_FALSE);
    set_pointer(state, VERTEX, 0, position, GL_FLOAT, stride,
                (const void *) ((uintptr_t) pointer + position_offset), GL_FALSE, GL_FALSE);
    pthread_mutex_unlock(&state->group->lock);
}

void vertex_bind_buffer(struct vertex_state *state, GLenum target, GLuint buffer) {
    if (target != GL_ARRAY_BUFFER && target != GL_ELEMENT_ARRAY_BUFFER)
        return;
    // also read by other contexts of the group when they delete buffers
    pthread_mutex_lock(&state->group->lock);
    if (target == GL_ARRAY_BUFFER) {
        state->array_buffer = buffer;
        state->array_buffer_deleted = GL_FALSE;
    } else {
        state->applied->elements = current_values(state)->elements = buffer;
        state->element_buffer_deleted = GL_FALSE;
    }
    pthread_mutex_unlock(&state->group->lock);
}

static void clear_buffer(struct vertex_values *values, GLuint name, int current, int applied) {
    if (!values)
        return;
    if (!applied || current) {
        if (values->elements == name)
            values->elements = 0;
    }
    for (size_t i = 0; i < array_count(values); i++) {
        struct vertex_array *a = &values->arrays[i];
        if (a->buffer != name)
            continue;
        if (applied && (!current || a->stale)) {
            a->stale = GL_TRUE;
        } else {
            a->buffer = 0;
            if (!current) {
                a->enabled = GL_FALSE;
                a->pointer = NULL;
            }
        }
    }
}

static void detach_stale_arrays(struct vertex_state *state, GLuint name) {
    struct vertex_values *applied = state->applied;
    GLenum texture = state->client_texture;
    int changed = 0;
    for (size_t i = 0; i < array_count(applied); i++) {
        struct vertex_array *a = &applied->arrays[i];
        if (!a->stale || a->buffer != name)
            continue;
        if (!changed && state->array_buffer)
            host_glBindBuffer(GL_ARRAY_BUFFER, 0);
        changed = 1;
        unsigned slot = i < TEXCOORD ? i : i < TEXCOORD + (size_t) applied->textures ? TEXCOORD : ATTRIB;
        if (slot == TEXCOORD) {
            texture = GL_TEXTURE0 + i - TEXCOORD;
            host_glClientActiveTexture(texture);
        }
        GLuint index = slot == ATTRIB ? i - TEXCOORD - applied->textures : 0;
        replay_pointer(slot, index, a);
        a->buffer = 0;
        a->stale = GL_FALSE;
    }
    if (texture != state->client_texture)
        host_glClientActiveTexture(state->client_texture);
    if (changed && state->array_buffer) {
        host_glBindBuffer(GL_ARRAY_BUFFER, state->array_buffer);
        state->array_buffer_deleted = GL_FALSE;
    }
}

void vertex_delete_buffers(struct vertex_group *group, struct vertex_state *state, GLsizei count, const GLuint *names) {
    pthread_mutex_lock(&group->lock);
    for (GLsizei i = 0; i < count; i++) {
        GLuint name = names[i];
        if (!name)
            continue;
        // macOS keeps the deleted storage for the arrays of objects that are not bound. A host buffer without a name
        // cannot be bound again, so these arrays lose it, and a new buffer of the same name does not end up in them.
        for (struct vertex_object *o = group->objects; o; o = o->next)
            clear_buffer(o->values, name, state && o == state->bound, 0);
        for (struct vertex_state *s = group->contexts; s; s = s->next) {
            clear_buffer(s->zero, name, s == state && !s->bound, 0);
            if (s->applied->elements == name) {
                if (s == state && s->element_buffer_deleted)
                    host_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                s->element_buffer_deleted = s != state;
            }
            if (s->array_buffer == name) {
                // In a second context the host can retain a binding after its
                // name has left the namespace. Another delete won't detach it.
                if (s == state) {
                    if (s->array_buffer_deleted)
                        host_glBindBuffer(GL_ARRAY_BUFFER, 0);
                    s->array_buffer = 0;
                }
                s->array_buffer_deleted = s != state;
            }
            if (s == state)
                detach_stale_arrays(s, name);
            clear_buffer(s->applied, name, s == state, 1);
            for (struct vertex_snapshot *snapshot = s->snapshots; snapshot; snapshot = snapshot->next) {
                clear_buffer(snapshot->values, name, 0, 0);
                if (snapshot->array_buffer == name)
                    snapshot->array_buffer = 0;
            }
        }
    }
    pthread_mutex_unlock(&group->lock);
}

struct vertex_snapshot *vertex_save(struct vertex_state *state) {
    struct vertex_snapshot *snapshot = malloc(sizeof(*snapshot));
    if (!snapshot)
        return NULL;
    snapshot->values = values_create(state->applied->textures, state->applied->attribs);
    if (!snapshot->values) {
        free(snapshot);
        return NULL;
    }
    pthread_mutex_lock(&state->group->lock);
    copy_values(snapshot->values, state->applied);
    snapshot->name = vertex_binding(state);
    snapshot->array_buffer = state->array_buffer;
    snapshot->client_texture = state->client_texture;
    snapshot->state = state;
    snapshot->next = state->snapshots;
    state->snapshots = snapshot;
    pthread_mutex_unlock(&state->group->lock);
    return snapshot;
}

int vertex_restore(struct vertex_state *state, const struct vertex_snapshot *snapshot) {
    pthread_mutex_lock(&state->group->lock);
    struct vertex_object *object = snapshot->name ? prepare_object(state, snapshot->name) : NULL;
    if (!snapshot->name || object) {
        copy_values(object ? object->values : state->zero, snapshot->values);
        select_object(state, object);
        if (state->array_buffer != snapshot->array_buffer) {
            host_glBindBuffer(GL_ARRAY_BUFFER, snapshot->array_buffer);
            state->array_buffer_deleted = GL_FALSE;
        }
        if (state->client_texture != snapshot->client_texture)
            host_glClientActiveTexture(snapshot->client_texture);
        state->array_buffer = snapshot->array_buffer;
        state->client_texture = snapshot->client_texture;
    }
    pthread_mutex_unlock(&state->group->lock);
    return !snapshot->name || object != NULL;
}

void vertex_snapshot_destroy(struct vertex_snapshot *snapshot) {
    if (!snapshot)
        return;
    struct vertex_state *state = snapshot->state;
    pthread_mutex_lock(&state->group->lock);
    struct vertex_snapshot **link = &state->snapshots;
    while (*link != snapshot)
        link = &(*link)->next;
    *link = snapshot->next;
    pthread_mutex_unlock(&state->group->lock);
    free(snapshot->values);
    free(snapshot);
}

struct vertex_element vertex_get_element(const struct vertex_state *state) {
    return state->applied->element;
}

void vertex_set_element(struct vertex_state *state, const struct vertex_element *element) {
    pthread_mutex_lock(&state->group->lock);
    state->applied->element = current_values(state)->element = *element;
    pthread_mutex_unlock(&state->group->lock);
}

const void *vertex_element_offset(const struct vertex_element *element, GLint first) {
    uintptr_t size = element->type == GL_UNSIGNED_BYTE ? 1 : element->type == GL_UNSIGNED_SHORT ? 2 : 4;
    return (const void *) ((uintptr_t) element->pointer + (uintptr_t) first * size);
}
