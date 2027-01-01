// Copyright (C) 2026 Lubos Dolezel
//
// GL_ATI_texture_env_combine3 on a host driver without it.
//
// The extension adds three functions to the texture environment mode GL_COMBINE (Arg0 * Arg2 + Arg1, the same - 0.5,
// and Arg0 * Arg2 - Arg1) and the sources GL_ZERO and GL_ONE. A legacy context lists it on macOS. Mesa has it; the driver
// of NVIDIA rejects the three functions and GL_ONE with GL_INVALID_ENUM.
//
// What the program sets is kept in the texture environment of the host, in parameters that
// GL_NV_texture_env_combine4 added and that mean nothing in the mode GL_COMBINE. So glPushAttrib, display lists and the
// other contexts need no care:
//  - GL_OPERAND3_RGB_NV (_ALPHA_NV) is GL_SRC_COLOR (GL_SRC_ALPHA), not its initial value, while the function is one of
//    the three; GL_COMBINE_RGB (_ALPHA) then holds GL_ADD, GL_ADD_SIGNED or GL_SUBTRACT for it.
//  - The source GL_ONE is the name of the unit's own texture, GL_TEXTUREi of unit i. A program that names
//    the own texture that way gets GL_TEXTURE, which is the same texture, and a bit in GL_SOURCE3_RGB_NV (_ALPHA_NV), so
//    that glGetTexEnv answers what was set.
//
// A draw call with such a unit enabled is made with a fragment program that does the work of the whole texture
// environment, color sum and fog; the program's constants are bindings of the OpenGL state. Until a program sets
// one of the modes nothing here runs in a draw call. From then on the state that decides about it is mirrored here, as
// asking the host for all of it before each draw call takes longer than the call: the generated gl* functions report
// what changes it (state_change() in gen/gl_host_args.py), and what cannot be followed is asked for again.
//
// Limits: state changes inside a display list that also draws are not followed (the list is drawn with the
// environment at the call), GL_ONE in a list belongs to the unit that is active while the list is compiled, and
// GL_COMPILE_AND_EXECUTE draws as the host does; a texture whose mipmap chain is incomplete is not taken for a disabled one.
#include "texture_combine3.h"
#include "gl_exports.h"
#include <OpenGL/glext.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef GL_COMBINE4_NV
#define GL_COMBINE4_NV 0x8503
#endif
#define SOURCE3_RGB_NV 0x8583
#define SOURCE3_ALPHA_NV 0x858B
#define OPERAND3_RGB_NV 0x8593
#define OPERAND3_ALPHA_NV 0x859B
#define REGISTER_COMBINERS_NV 0x8522
#define TEXTURE_RECTANGLE 0x84F5

enum { MAX_UNITS = 8, RGB = 0, ALPHA = 1 };

// What the texture function of the modes other than GL_COMBINE depends on
enum base_format { BASE_RGBA, BASE_RGB, BASE_LUMINANCE, BASE_LUMINANCE_ALPHA, BASE_ALPHA, BASE_INTENSITY };

struct combiner {
    GLenum function, source[3], operand[3];
    int scale;
};

struct unit_key {
    GLenum target;  // 0: disabled
    GLenum mode;
    int shadow;
    enum base_format format;  // not for GL_COMBINE
    struct combiner part[2];  // for GL_COMBINE; what the function does not use is 0
};

struct program_key {
    struct unit_key units[MAX_UNITS];
    GLenum fog;  // 0: off
    int color_sum;
};

struct combine3_program {
    struct program_key key;
    GLuint name;  // 0: the driver refused it
    struct combine3_program *next;
};

// The texture environment of a unit as the program set it
struct environment {
    int known;
    GLenum mode;
    struct combiner part[2];
};

// What textures the unit
struct unit_texture {
    unsigned serial;  // of g_textures_serial when it was read; 0: not known
    GLenum target;
    int shadow;
    enum base_format format;
};

enum { TARGETS = 5, CAPS = 6 };
static const GLenum kTargets[TARGETS] = {  // the first enabled one textures the unit
    GL_TEXTURE_CUBE_MAP, GL_TEXTURE_3D, TEXTURE_RECTANGLE, GL_TEXTURE_2D, GL_TEXTURE_1D
};
enum { CAP_FOG, CAP_LIGHTING, CAP_COLOR_SUM, CAP_FRAGMENT_PROGRAM, CAP_VERTEX_PROGRAM, CAP_REGISTER_COMBINERS };
static const GLenum kCaps[CAPS] = {
    GL_FOG, GL_LIGHTING, GL_COLOR_SUM, GL_FRAGMENT_PROGRAM_ARB, GL_VERTEX_PROGRAM_ARB, REGISTER_COMBINERS_NV
};

struct combine3_state {
    struct combine3_program *programs;
    GLint units;
    int inside_begin;
    int active;

    // The mirror
    struct environment environments[MAX_UNITS];
    struct unit_texture textures[MAX_UNITS];
    int enables_known;
    unsigned char targets[MAX_UNITS];  // a bit per kTargets
    unsigned caps;                     // a bit per kCaps
    int active_unit;                   // -1: not known
    int list_known;
    GLint list;                        // the display list that is compiled, or 0
    int bindings_known;
    GLint fragment_program, shader, fog_mode, color_control;
};

#define HOST_FUNCTIONS(X) \
    X(void, TexEnvi, (GLenum, GLenum, GLint)) \
    X(void, TexEnvf, (GLenum, GLenum, GLfloat)) \
    X(void, TexEnviv, (GLenum, GLenum, const GLint *)) \
    X(void, TexEnvfv, (GLenum, GLenum, const GLfloat *)) \
    X(void, GetTexEnviv, (GLenum, GLenum, GLint *)) \
    X(void, GetTexEnvfv, (GLenum, GLenum, GLfloat *)) \
    X(void, GetIntegerv, (GLenum, GLint *)) \
    X(GLboolean, IsEnabled, (GLenum)) \
    X(void, Enable, (GLenum)) \
    X(void, Disable, (GLenum)) \
    X(void, GetMultiTexEnvivEXT, (GLenum, GLenum, GLenum, GLint *)) \
    X(void, GetMultiTexEnvfvEXT, (GLenum, GLenum, GLenum, GLfloat *)) \
    X(void, GetMultiTexLevelParameterivEXT, (GLenum, GLenum, GLint, GLenum, GLint *)) \
    X(void, GetMultiTexParameterivEXT, (GLenum, GLenum, GLenum, GLint *)) \
    X(GLboolean, IsEnabledIndexedEXT, (GLenum, GLuint)) \
    X(void, BindProgramARB, (GLenum, GLuint)) \
    X(void, ProgramStringARB, (GLenum, GLenum, GLsizei, const void *)) \
    X(void, GetProgramivARB, (GLenum, GLenum, GLint *)) \
    X(void, DeleteProgramsARB, (GLsizei, const GLuint *))

static struct {
#define X(result, name, args) result (*name) args;
    HOST_FUNCTIONS(X)
#undef X
    int complete;
} host;
static pthread_once_t g_loaded = PTHREAD_ONCE_INIT;
// Counts what changes textures. A texture may be changed in another context than the one it is drawn in.
static atomic_uint g_textures_serial = 1;

static void loadHost(void) {
    host.complete = 1;
#define X(result, name, args) \
    host.name = (result (*) args) _CGLHostFunction("gl" #name); \
    if (host.name == NULL) \
        host.complete = 0;
    HOST_FUNCTIONS(X)
#undef X
}

static int listHas(const char *list, const char *name) {
    size_t length = strlen(name);
    for (const char *p = list; p != NULL && (p = strstr(p, name)) != NULL; p += length) {
        if ((p == list || p[-1] == ' ') && (p[length] == ' ' || p[length] == '\0'))
            return 1;
    }
    return 0;
}

int combine3_possible(const char *host_extensions) {
    static const char *const needed[] = {
        "GL_NV_texture_env_combine4", "GL_ARB_texture_env_combine", "GL_ARB_fragment_program",
        "GL_ARB_fragment_program_shadow", "GL_EXT_direct_state_access",
    };
    for (size_t i = 0; i < sizeof(needed) / sizeof(needed[0]); i++) {
        if (!listHas(host_extensions, needed[i]))
            return 0;
    }
    pthread_once(&g_loaded, loadHost);
    return host.complete;
}

struct combine3_state *combine3_create(void) {
    struct combine3_state *state = calloc(1, sizeof(*state));
    if (state == NULL)
        return NULL;
    host.GetIntegerv(GL_MAX_TEXTURE_UNITS, &state->units);
    if (state->units > MAX_UNITS)
        state->units = MAX_UNITS;
    state->active_unit = -1;
    return state;
}

#pragma mark - The texture environment as the program sees it

static int isCombineFunction(GLint value) {
    switch (value) {
    case GL_REPLACE: case GL_MODULATE: case GL_ADD: case GL_ADD_SIGNED: case GL_INTERPOLATE: case GL_SUBTRACT:
    case GL_DOT3_RGB: case GL_DOT3_RGBA:
        return 1;
    default:
        return 0;
    }
}

static int isSource(GLenum pname) {
    return (pname >= GL_SOURCE0_RGB && pname <= GL_SOURCE2_RGB)
        || (pname >= GL_SOURCE0_ALPHA && pname <= GL_SOURCE2_ALPHA);
}

static int inUse(void) {
    return atomic_load_explicit(&gl_note_draws, memory_order_relaxed) & GL_NOTE_COMBINE3;
}

static int activeUnit(struct combine3_state *state) {
    if (state->active_unit < 0 || !inUse()) {
        GLint active = GL_TEXTURE0;
        host.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        state->active_unit = active - GL_TEXTURE0;
    }
    return state->active_unit;
}

static int compilesList(struct combine3_state *state) {
    if (!state->list_known || !inUse()) {
        host.GetIntegerv(GL_LIST_INDEX, &state->list);
        state->list_known = 1;
    }
    return state->list != 0;
}

// The three bits kept in the fourth source: whether the program named the own texture of the unit by its number.
static const GLenum kBitSources[8] = {
    GL_ZERO, GL_TEXTURE, GL_CONSTANT, GL_PRIMARY_COLOR, GL_PREVIOUS, GL_TEXTURE0, GL_TEXTURE1, GL_TEXTURE2
};

static const GLenum kCombine[2] = { GL_COMBINE_RGB, GL_COMBINE_ALPHA };
static const GLenum kSource[2] = { GL_SOURCE0_RGB, GL_SOURCE0_ALPHA };
static const GLenum kOperand[2] = { GL_OPERAND0_RGB, GL_OPERAND0_ALPHA };
static const GLenum kScale[2] = { GL_RGB_SCALE, GL_ALPHA_SCALE };
static const GLenum kMarker[2] = { OPERAND3_RGB_NV, OPERAND3_ALPHA_NV };
static const GLint kMarked[2] = { GL_SRC_COLOR, GL_SRC_ALPHA };
static const GLint kUnmarked[2] = { GL_ONE_MINUS_SRC_COLOR, GL_ONE_MINUS_SRC_ALPHA };
static const GLenum kNamed[2] = { SOURCE3_RGB_NV, SOURCE3_ALPHA_NV };

static int isAdded(GLenum function) {
    return function == GL_MODULATE_ADD_ATI || function == GL_MODULATE_SIGNED_ADD_ATI
        || function == GL_MODULATE_SUBTRACT_ATI;
}

static GLint unitEnv(GLint unit, GLenum pname) {
    GLint value = 0;
    host.GetMultiTexEnvivEXT(GL_TEXTURE0 + unit, GL_TEXTURE_ENV, pname, &value);
    return value;
}

// The environment of the unit, from the host if it is not known.
static struct environment *environmentOf(struct combine3_state *state, int unit) {
    struct environment *environment = &state->environments[unit];
    if (environment->known)
        return environment;
    environment->mode = (GLenum) unitEnv(unit, GL_TEXTURE_ENV_MODE);
    for (int p = RGB; p <= ALPHA; p++) {
        struct combiner *part = &environment->part[p];
        part->function = (GLenum) unitEnv(unit, kCombine[p]);
        if (unitEnv(unit, kMarker[p]) == kMarked[p])
            part->function = part->function == GL_ADD ? GL_MODULATE_ADD_ATI
                : part->function == GL_ADD_SIGNED ? GL_MODULATE_SIGNED_ADD_ATI : GL_MODULATE_SUBTRACT_ATI;
        GLenum kept = (GLenum) unitEnv(unit, kNamed[p]);
        unsigned named = 0;
        while (named < 7 && kBitSources[named] != kept)
            named++;
        for (unsigned i = 0; i < 3; i++) {
            GLenum source = (GLenum) unitEnv(unit, kSource[p] + i), own = GL_TEXTURE0 + (GLenum) unit;
            part->source[i] = source == own ? GL_ONE : source == GL_TEXTURE && (named & (1u << i)) ? own : source;
            part->operand[i] = (GLenum) unitEnv(unit, kOperand[p] + i);
        }
        GLfloat scale = 1;
        host.GetMultiTexEnvfvEXT(GL_TEXTURE0 + unit, GL_TEXTURE_ENV, kScale[p], &scale);
        part->scale = (int) scale;
    }
    environment->known = 1;
    return environment;
}

static void useModes(void) {
    if (!inUse())
        atomic_fetch_or_explicit(&gl_note_draws, GL_NOTE_COMBINE3, memory_order_relaxed);
}

// Sets one of the three functions, or notes that the function is another one now. Returns whether the host has all.
static int setFunction(struct combine3_state *state, int p, GLint value) {
    int added = isAdded((GLenum) value), compiles = compilesList(state);
    if (added)
        useModes();
    else if (!isCombineFunction(value))
        return 0;
    struct combiner *part = compiles ? NULL : &environmentOf(state, activeUnit(state))->part[p];
    if (part == NULL || isAdded(part->function) != added)
        host.TexEnvi(GL_TEXTURE_ENV, kMarker[p], added ? kMarked[p] : kUnmarked[p]);
    if (part != NULL)
        part->function = (GLenum) value;
    if (added)
        host.TexEnvi(GL_TEXTURE_ENV, kCombine[p], value == GL_MODULATE_ADD_ATI ? GL_ADD
                     : value == GL_MODULATE_SIGNED_ADD_ATI ? GL_ADD_SIGNED : GL_SUBTRACT);
    return added;
}

static int setSource(struct combine3_state *state, int p, int index, GLint value) {
    int unit = activeUnit(state);
    GLint own = GL_TEXTURE0 + unit;
    if (value == GL_ONE)
        useModes();
    if (!compilesList(state) && unit < state->units) {
        struct combiner *part = &environmentOf(state, unit)->part[p];
        int known = value == GL_ZERO || value == GL_ONE || value == GL_TEXTURE || value == GL_CONSTANT
            || value == GL_PRIMARY_COLOR || value == GL_PREVIOUS
            || (value >= GL_TEXTURE0 && value < GL_TEXTURE0 + state->units);
        if (!known)
            return 0;  // an error, which the host raises
        if ((part->source[index] == (GLenum) own) != (value == own)) {
            unsigned bits = 0;
            for (int i = 0; i < 3; i++)
                bits |= (unsigned) ((i == index ? value : (GLint) part->source[i]) == own) << i;
            host.TexEnvi(GL_TEXTURE_ENV, kNamed[p], (GLint) kBitSources[bits]);
        }
        part->source[index] = (GLenum) value;
    }
    if (value != GL_ONE && value != own)
        return 0;
    host.TexEnvi(GL_TEXTURE_ENV, kSource[p] + (GLenum) index, value == GL_ONE ? own : GL_TEXTURE);
    return 1;
}

// Before a parameter of the texture environment is set. Returns whether it is done, as the host has to be told
// something else than the program says.
static int setParameter(GLenum target, GLenum pname, GLint value) {
    if (target != GL_TEXTURE_ENV)
        return 0;
    int used = inUse();
    int p = pname == GL_COMBINE_ALPHA || (pname >= GL_SOURCE0_ALPHA && pname <= GL_SOURCE2_ALPHA)
        || (pname >= GL_OPERAND0_ALPHA && pname <= GL_OPERAND2_ALPHA) || pname == GL_ALPHA_SCALE ? ALPHA : RGB;
    int source = isSource(pname);
    if (!used && !isAdded((GLenum) value)
        && !(source && (value == GL_ONE || (value >= GL_TEXTURE0 && value < GL_TEXTURE0 + MAX_UNITS))))
        return 0;
    struct combine3_state *state = _CGLCurrentCombine3();
    if (state == NULL)
        return 0;
    if (pname == kCombine[p])
        return setFunction(state, p, value);
    if (source)
        return setSource(state, p, (int) (pname - kSource[p]), value);
    if (!used || compilesList(state) || activeUnit(state) >= state->units)
        return 0;
    struct environment *environment = &state->environments[activeUnit(state)];
    if (!environment->known)
        return 0;
    if (pname == GL_TEXTURE_ENV_MODE) {
        if (value == GL_COMBINE || value == GL_MODULATE || value == GL_REPLACE || value == GL_ADD || value == GL_BLEND
            || value == GL_DECAL)
            environment->mode = (GLenum) value;
        else
            environment->known = 0;
    } else if (pname >= kOperand[p] && pname <= kOperand[p] + 2) {
        if (value == GL_SRC_ALPHA || value == GL_ONE_MINUS_SRC_ALPHA
            || (p == RGB && (value == GL_SRC_COLOR || value == GL_ONE_MINUS_SRC_COLOR)))
            environment->part[p].operand[pname - kOperand[p]] = (GLenum) value;
    } else if (pname == kScale[p]) {
        if (value == 1 || value == 2 || value == 4)
            environment->part[p].scale = value;
    }
    return 0;
}

static GLint answered(GLenum target, GLenum pname, GLint value) {
    struct combine3_state *state = target == GL_TEXTURE_ENV ? _CGLCurrentCombine3() : NULL;
    if (state == NULL)
        return value;
    int unit = activeUnit(state), p = pname == GL_COMBINE_ALPHA || pname >= GL_SOURCE0_ALPHA ? ALPHA : RGB;
    if (unit >= state->units)
        return value;
    if (!inUse())  // nothing is followed yet
        state->environments[unit].known = 0;
    const struct combiner *part = &environmentOf(state, unit)->part[p];
    return (GLint) (isSource(pname) ? part->source[pname - kSource[p]] : part->function);
}

#pragma mark - What changes the state

void combine3_changed(enum gl_state_change change, GLenum value) {
    struct combine3_state *state = _CGLCurrentCombine3();
    if (change == GL_CHANGES_TEXTURES) {
        atomic_fetch_add_explicit(&g_textures_serial, 1, memory_order_relaxed);
        return;
    }
    if (state == NULL)
        return;
    switch (change) {
    case GL_CHANGES_ACTIVE_UNIT:
        if (!compilesList(state))
            state->active_unit = value >= GL_TEXTURE0 && value < GL_TEXTURE0 + 32 ? (int) (value - GL_TEXTURE0) : -1;
        return;
    case GL_CHANGES_ENABLE:
    case GL_CHANGES_DISABLE:
        if (!state->enables_known || compilesList(state))
            return;
        for (int i = 0; i < CAPS; i++) {
            if (kCaps[i] == value)
                state->caps = change == GL_CHANGES_ENABLE ? state->caps | 1u << i : state->caps & ~(1u << i);
        }
        for (int i = 0; i < TARGETS; i++) {
            if (kTargets[i] != value)
                continue;
            int unit = activeUnit(state);
            if (unit >= state->units)
                return;
            unsigned bits = state->targets[unit];
            state->targets[unit] = (unsigned char) (change == GL_CHANGES_ENABLE ? bits | 1u << i : bits & ~(1u << i));
            state->textures[unit].serial = 0;
        }
        return;
    case GL_CHANGES_BINDINGS:
        state->bindings_known = 0;
        return;
    default:  // attributes were popped, a list was called, compiled or begun
        for (int i = 0; i < state->units; i++) {
            state->environments[i].known = 0;
            state->textures[i].serial = 0;
        }
        state->enables_known = state->bindings_known = state->list_known = 0;
        state->active_unit = -1;
        return;
    }
}

void override_glTexEnvi(GLenum target, GLenum pname, GLint value) {
    pthread_once(&g_loaded, loadHost);
    if (!setParameter(target, pname, value))
        host.TexEnvi(target, pname, value);
}

void override_glTexEnvf(GLenum target, GLenum pname, GLfloat value) {
    pthread_once(&g_loaded, loadHost);
    if (!setParameter(target, pname, (GLint) value))
        host.TexEnvf(target, pname, value);
}

static int isAnswered(GLenum pname) {
    return pname == GL_COMBINE_RGB || pname == GL_COMBINE_ALPHA || isSource(pname);
}

void override_glTexEnviv(GLenum target, GLenum pname, const GLint *values) {
    pthread_once(&g_loaded, loadHost);
    if (pname == GL_TEXTURE_ENV_COLOR || !setParameter(target, pname, values[0]))
        host.TexEnviv(target, pname, values);
}

void override_glTexEnvfv(GLenum target, GLenum pname, const GLfloat *values) {
    pthread_once(&g_loaded, loadHost);
    if (pname == GL_TEXTURE_ENV_COLOR || !setParameter(target, pname, (GLint) values[0]))
        host.TexEnvfv(target, pname, values);
}

void override_glGetTexEnviv(GLenum target, GLenum pname, GLint *values) {
    pthread_once(&g_loaded, loadHost);
    host.GetTexEnviv(target, pname, values);
    if (isAnswered(pname))
        values[0] = answered(target, pname, values[0]);
}

void override_glGetTexEnvfv(GLenum target, GLenum pname, GLfloat *values) {
    pthread_once(&g_loaded, loadHost);
    host.GetTexEnvfv(target, pname, values);
    if (isAnswered(pname))
        values[0] = (GLfloat) answered(target, pname, (GLint) values[0]);
}

#pragma mark - Drawing

// How many arguments the combiner function has
static int argumentCount(GLenum function) {
    switch (function) {
    case GL_REPLACE: return 1;
    case GL_INTERPOLATE: case GL_MODULATE_ADD_ATI: case GL_MODULATE_SIGNED_ADD_ATI: case GL_MODULATE_SUBTRACT_ATI: return 3;
    default: return 2;
    }
}

static GLint levelParameter(GLint unit, GLenum target, GLenum pname) {
    GLint value = 0;
    host.GetMultiTexLevelParameterivEXT(GL_TEXTURE0 + unit,
        target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : target, 0, pname, &value);
    return value;
}

static enum base_format baseFormat(GLint unit, GLenum target, int depth) {
    if (depth) {
        GLint mode = GL_LUMINANCE;
        host.GetMultiTexParameterivEXT(GL_TEXTURE0 + unit, target, GL_DEPTH_TEXTURE_MODE, &mode);
        return mode == GL_INTENSITY ? BASE_INTENSITY : mode == GL_ALPHA ? BASE_ALPHA : BASE_LUMINANCE;
    }
    int alpha = levelParameter(unit, target, GL_TEXTURE_ALPHA_SIZE) > 0;
    if (levelParameter(unit, target, GL_TEXTURE_RED_SIZE) > 0)
        return alpha ? BASE_RGBA : BASE_RGB;
    if (levelParameter(unit, target, GL_TEXTURE_LUMINANCE_SIZE) > 0)
        return alpha ? BASE_LUMINANCE_ALPHA : BASE_LUMINANCE;
    if (levelParameter(unit, target, GL_TEXTURE_INTENSITY_SIZE) > 0)
        return BASE_INTENSITY;
    return alpha ? BASE_ALPHA : BASE_RGBA;
}

static void readEnables(struct combine3_state *state) {
    if (state->enables_known)
        return;
    state->caps = 0;
    for (int i = 0; i < CAPS; i++)
        state->caps |= (unsigned) (host.IsEnabled(kCaps[i]) != 0) << i;
    for (int unit = 0; unit < state->units; unit++) {
        state->targets[unit] = 0;
        for (int i = 0; i < TARGETS; i++)
            state->targets[unit] |= (unsigned char) ((host.IsEnabledIndexedEXT(kTargets[i], (GLuint) unit) != 0) << i);
    }
    state->enables_known = 1;
}

static int hasCap(const struct combine3_state *state, int cap) {
    return (state->caps >> cap) & 1;
}

static void readBindings(struct combine3_state *state) {
    if (state->bindings_known)
        return;
    host.GetProgramivARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_BINDING_ARB, &state->fragment_program);
    host.GetIntegerv(GL_CURRENT_PROGRAM, &state->shader);
    host.GetIntegerv(GL_FOG_MODE, &state->fog_mode);
    host.GetIntegerv(GL_LIGHT_MODEL_COLOR_CONTROL, &state->color_control);
    state->bindings_known = 1;
}

// The texture of the unit: that of the enabled target of the most dimensions, if it has an image.
static const struct unit_texture *textureOf(struct combine3_state *state, int unit) {
    struct unit_texture *texture = &state->textures[unit];
    unsigned serial = atomic_load_explicit(&g_textures_serial, memory_order_relaxed);
    if (texture->serial == serial)
        return texture;
    memset(texture, 0, sizeof(*texture));
    texture->serial = serial;
    for (int i = 0; i < TARGETS; i++) {
        if (!(state->targets[unit] & (1u << i)))
            continue;
        GLenum target = kTargets[i];
        if (levelParameter(unit, target, GL_TEXTURE_WIDTH) <= 0)
            break;
        texture->target = target;
        int depth = levelParameter(unit, target, GL_TEXTURE_DEPTH_SIZE) > 0;
        if (depth) {
            GLint compare = GL_NONE;
            host.GetMultiTexParameterivEXT(GL_TEXTURE0 + unit, target, GL_TEXTURE_COMPARE_MODE, &compare);
            texture->shadow = compare != GL_NONE;
        }
        texture->format = baseFormat(unit, target, depth);
        break;
    }
    return texture;
}

// Whether an enabled unit uses something that the host lacks.
static int needsProgram(struct combine3_state *state) {
    readEnables(state);
    for (int unit = 0; unit < state->units; unit++) {
        if (state->targets[unit] == 0)
            continue;
        const struct environment *environment = environmentOf(state, unit);
        if (environment->mode != GL_COMBINE)
            continue;
        for (int p = RGB; p <= ALPHA; p++) {
            const struct combiner *part = &environment->part[p];
            int lacking = isAdded(part->function);
            for (int i = 0; i < argumentCount(part->function); i++)
                lacking |= part->source[i] == GL_ONE;
            if (lacking)
                return textureOf(state, unit)->target != 0;
        }
    }
    return 0;
}

// Describes the fixed-function fragment work of the current state.
static void readKey(struct combine3_state *state, struct program_key *key) {
    memset(key, 0, sizeof(*key));
    for (int i = 0; i < state->units; i++) {
        struct unit_key *unit = &key->units[i];
        const struct unit_texture *texture = state->targets[i] ? textureOf(state, i) : NULL;
        if (texture == NULL || texture->target == 0)
            continue;
        const struct environment *environment = environmentOf(state, i);
        unit->target = texture->target;
        unit->shadow = texture->shadow;
        unit->mode = environment->mode;
        if (unit->mode != GL_COMBINE) {
            unit->format = texture->format;
            continue;
        }
        for (int p = RGB; p <= ALPHA; p++) {
            const struct combiner *from = &environment->part[p];
            unit->part[p].function = from->function;
            unit->part[p].scale = from->scale;
            for (int k = 0; k < argumentCount(from->function); k++) {
                unit->part[p].source[k] = from->source[k];
                unit->part[p].operand[k] = from->operand[k];
            }
        }
    }
    if (hasCap(state, CAP_FOG))
        key->fog = (GLenum) state->fog_mode;
    if (hasCap(state, CAP_LIGHTING) && !hasCap(state, CAP_VERTEX_PROGRAM))
        key->color_sum = state->color_control == GL_SEPARATE_SPECULAR_COLOR;
    else
        key->color_sum = hasCap(state, CAP_COLOR_SUM);
}

struct text {
    char buffer[8192];
    size_t length;
};

static void add(struct text *text, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void add(struct text *text, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int written = vsnprintf(text->buffer + text->length, sizeof(text->buffer) - text->length, format, arguments);
    va_end(arguments);
    if (written > 0)
        text->length += (size_t) written;
    if (text->length >= sizeof(text->buffer))
        text->length = sizeof(text->buffer) - 1;
}

static const char *sampler(const struct unit_key *unit) {
    switch (unit->target) {
    case GL_TEXTURE_CUBE_MAP: return "CUBE";
    case GL_TEXTURE_3D: return "3D";
    case TEXTURE_RECTANGLE: return unit->shadow ? "SHADOWRECT" : "RECT";
    case GL_TEXTURE_1D: return unit->shadow ? "SHADOW1D" : "1D";
    default: return unit->shadow ? "SHADOW2D" : "2D";
    }
}

static void addArgument(struct text *text, const struct program_key *key, int unit, int part, int index) {
    static const char *const masks[2] = { "rgb", "a" };
    GLenum source = key->units[unit].part[part].source[index], operand = key->units[unit].part[part].operand[index];
    int inverted = operand == GL_ONE_MINUS_SRC_COLOR || operand == GL_ONE_MINUS_SRC_ALPHA;
    char from[48];
    if (source == GL_ZERO || source == GL_ONE) {
        add(text, "MOV a%d.%s, k.%c;\n", index, masks[part], (source == GL_ONE) != inverted ? 'y' : 'x');
        return;
    }
    if (source == GL_TEXTURE)
        snprintf(from, sizeof(from), "t%d", unit);
    else if (source >= GL_TEXTURE0 && source < GL_TEXTURE0 + MAX_UNITS)
        // a unit that is off has no defined color here
        snprintf(from, sizeof(from), key->units[source - GL_TEXTURE0].target ? "t%d" : "k.xxxy", (int) (source - GL_TEXTURE0));
    else if (source == GL_CONSTANT)
        snprintf(from, sizeof(from), "state.texenv[%d].color", unit);
    else if (source == GL_PRIMARY_COLOR)
        snprintf(from, sizeof(from), "fragment.color.primary");
    else
        snprintf(from, sizeof(from), "c");
    int of_alpha = part == RGB && (operand == GL_SRC_ALPHA || operand == GL_ONE_MINUS_SRC_ALPHA);
    if (of_alpha) {
        add(text, "MOV x, %s;\n", from);
        snprintf(from, sizeof(from), "x.a");
    }
    if (inverted)
        add(text, "SUB a%d.%s, k.y, %s;\n", index, masks[part], from);
    else
        add(text, "MOV a%d.%s, %s;\n", index, masks[part], from);
}

static void addCombiner(struct text *text, const struct program_key *key, int unit) {
    static const char *const masks[2] = { "rgb", "a" };
    const struct unit_key *u = &key->units[unit];
    int dot_alpha = u->part[RGB].function == GL_DOT3_RGBA;
    for (int part = RGB; part <= (dot_alpha ? RGB : ALPHA); part++) {
        for (int i = 0; i < argumentCount(u->part[part].function); i++)
            addArgument(text, key, unit, part, i);
        const char *m = masks[part];
        switch (u->part[part].function) {
        case GL_REPLACE: add(text, "MOV r.%s, a0;\n", m); break;
        case GL_MODULATE: add(text, "MUL r.%s, a0, a1;\n", m); break;
        case GL_ADD: add(text, "ADD r.%s, a0, a1;\n", m); break;
        case GL_ADD_SIGNED: add(text, "ADD r.%s, a0, a1;\nSUB r.%s, r, k.z;\n", m, m); break;
        case GL_INTERPOLATE: add(text, "LRP r.%s, a2, a0, a1;\n", m); break;
        case GL_SUBTRACT: add(text, "SUB r.%s, a0, a1;\n", m); break;
        case GL_MODULATE_ADD_ATI: add(text, "MAD r.%s, a0, a2, a1;\n", m); break;
        case GL_MODULATE_SIGNED_ADD_ATI: add(text, "MAD r.%s, a0, a2, a1;\nSUB r.%s, r, k.z;\n", m, m); break;
        case GL_MODULATE_SUBTRACT_ATI: add(text, "MAD r.%s, a0, a2, -a1;\n", m); break;
        case GL_DOT3_RGB: case GL_DOT3_RGBA:
            add(text, "SUB a0.rgb, a0, k.z;\nSUB a1.rgb, a1, k.z;\nDP3 r, a0, a1;\nMUL r, r, k.w;\n");
            break;
        }
    }
    // the results of both parts are made of the previous color, so it is replaced after both
    add(text, "MUL_SAT c.rgb, r, %d.0;\nMUL_SAT c.a, r, %d.0;\n", u->part[RGB].scale, u->part[ALPHA].scale);
}

// The texture functions of the other modes (OpenGL 2.1 specification, tables 3.22 and 3.23)
static void addSimple(struct text *text, const struct unit_key *u, int unit) {
    int color = u->format != BASE_ALPHA;
    int alpha = u->format != BASE_RGB && u->format != BASE_LUMINANCE;
    int intensity = u->format == BASE_INTENSITY;
    switch (u->mode) {
    case GL_REPLACE:
        if (color)
            add(text, "MOV c.rgb, t%d;\n", unit);
        if (alpha)
            add(text, "MOV c.a, t%d;\n", unit);
        break;
    case GL_DECAL:
        if (u->format == BASE_RGBA)
            add(text, "LRP c.rgb, t%d.a, t%d, c;\n", unit, unit);
        else
            add(text, "MOV c.rgb, t%d;\n", unit);
        break;
    case GL_BLEND:
        if (color)
            add(text, "LRP c.rgb, t%d, state.texenv[%d].color, c;\n", unit, unit);
        if (intensity)
            add(text, "LRP c.a, t%d, state.texenv[%d].color, c;\n", unit, unit);
        else if (alpha)
            add(text, "MUL c.a, c, t%d;\n", unit);
        break;
    case GL_ADD:
        if (color)
            add(text, "ADD_SAT c.rgb, c, t%d;\n", unit);
        if (intensity)
            add(text, "ADD_SAT c.a, c, t%d;\n", unit);
        else if (alpha)
            add(text, "MUL c.a, c, t%d;\n", unit);
        break;
    default:
        if (color)
            add(text, "MUL c.rgb, c, t%d;\n", unit);
        if (alpha)
            add(text, "MUL c.a, c, t%d;\n", unit);
        break;
    }
}

static void writeProgram(struct text *text, const struct program_key *key) {
    int shadow = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        shadow |= key->units[i].shadow;
    add(text, "!!ARBfp1.0\n");
    if (key->fog)
        add(text, "OPTION ARB_fog_%s;\n", key->fog == GL_LINEAR ? "linear" : key->fog == GL_EXP2 ? "exp2" : "exp");
    if (shadow)
        add(text, "OPTION ARB_fragment_program_shadow;\n");
    add(text, "PARAM k = { 0.0, 1.0, 0.5, 4.0 };\nTEMP c, r, x, a0, a1, a2;\nMOV c, fragment.color.primary;\n");
    for (int i = 0; i < MAX_UNITS; i++) {
        if (key->units[i].target)
            add(text, "TEMP t%d;\n%s t%d, fragment.texcoord[%d], texture[%d], %s;\n", i,
                key->units[i].target == GL_TEXTURE_CUBE_MAP ? "TEX" : "TXP", i, i, i, sampler(&key->units[i]));
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        if (!key->units[i].target)
            continue;
        if (key->units[i].mode == GL_COMBINE)
            addCombiner(text, key, i);
        else
            addSimple(text, &key->units[i], i);
    }
    if (key->color_sum)
        add(text, "ADD_SAT c.rgb, c, fragment.color.secondary;\n");
    add(text, "MOV result.color, c;\nEND\n");
}

// Program names of our own, far from the ones the host hands out and programs pick (see KEPT_FIRST_NAME in OpenGL.c)
#define FIRST_PROGRAM_NAME 0x7ffe0000u

// The program for the key, bound in place of the current one.
static int bindProgram(struct combine3_state *state, const struct program_key *key) {
    struct combine3_program *program = state->programs, *before = NULL;
    while (program != NULL && memcmp(&program->key, key, sizeof(*key)) != 0) {
        before = program;
        program = program->next;
    }
    if (program != NULL) {
        if (program->name == 0)
            return 0;
        if (before != NULL) {  // the ones in use stay in front
            before->next = program->next;
            program->next = state->programs;
            state->programs = program;
        }
        host.BindProgramARB(GL_FRAGMENT_PROGRAM_ARB, program->name);
        return 1;
    }
    struct text *text = calloc(1, sizeof(*text));
    program = calloc(1, sizeof(*program));
    if (text == NULL || program == NULL) {
        free(text);
        free(program);
        return 0;
    }
    static atomic_uint next = FIRST_PROGRAM_NAME;
    writeProgram(text, key);
    program->key = *key;
    program->name = atomic_fetch_add(&next, 1);
    program->next = state->programs;
    state->programs = program;
    host.BindProgramARB(GL_FRAGMENT_PROGRAM_ARB, program->name);
    host.ProgramStringARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei) text->length, text->buffer);
    GLint error = -1;
    host.GetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB, &error);
    free(text);
    if (error != -1) {
        host.DeleteProgramsARB(1, &program->name);
        program->name = 0;
        return 0;
    }
    return 1;
}

// Before a call that draws primitives. begins: the call is glBegin, and glEnd ends the drawing.
void combine3_before_primitives(int begins) {
    struct combine3_state *state = _CGLCurrentCombine3();
    if (state == NULL || (state->inside_begin && !begins))
        return;
    state->inside_begin = begins;
    if (compilesList(state) || !needsProgram(state))
        return;
    // the texture environment is not used at all with these
    readBindings(state);
    if (state->shader != 0 || hasCap(state, CAP_FRAGMENT_PROGRAM) || hasCap(state, CAP_REGISTER_COMBINERS))
        return;
    struct program_key key;
    readKey(state, &key);
    if (!bindProgram(state, &key)) {
        host.BindProgramARB(GL_FRAGMENT_PROGRAM_ARB, (GLuint) state->fragment_program);
        return;
    }
    state->active = 1;
    host.Enable(GL_FRAGMENT_PROGRAM_ARB);
}

// After it. ends: the call is glEnd.
void combine3_after_primitives(int ends) {
    struct combine3_state *state = _CGLCurrentCombine3();
    if (state == NULL || (state->inside_begin && !ends))
        return;
    state->inside_begin = 0;
    if (!state->active)
        return;
    state->active = 0;
    host.Disable(GL_FRAGMENT_PROGRAM_ARB);
    host.BindProgramARB(GL_FRAGMENT_PROGRAM_ARB, (GLuint) state->fragment_program);
}

void combine3_delete_programs(struct combine3_state *state) {
    while (state->programs != NULL) {
        struct combine3_program *program = state->programs;
        state->programs = program->next;
        if (program->name != 0)
            host.DeleteProgramsARB(1, &program->name);
        free(program);
    }
}
