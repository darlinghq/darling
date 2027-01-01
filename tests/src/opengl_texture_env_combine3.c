// Copyright (C) 2026 Lubos Dolezel
//
// GL_ATI_texture_env_combine3 in a legacy context. The expected colors are computed here from the tables of the
// extension's specification (registry.khronos.org/OpenGL/extensions/ATI/ATI_texture_env_combine3.txt) and of the
// OpenGL 2.1 specification, so the test says the same of a host driver that has the extension and of the framework's
// own implementation.
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNITS = 3, SIZE = 8 };

static int checks, failures;

static int check(int ok, const char *what) {
    checks++;
    if (!ok && failures++ < 40)
        printf("FAIL: %s\n", what);
    return ok;
}

struct part {
    GLenum function, source[3], operand[3];
    int scale;
};

struct stage {
    struct part rgb, alpha;
};

static const float kTexture[UNITS][4] = {
    { 51 / 255.f, 204 / 255.f, 102 / 255.f, 153 / 255.f },
    { 230 / 255.f, 26 / 255.f, 128 / 255.f, 77 / 255.f },
    { 128 / 255.f, 90 / 255.f, 240 / 255.f, 200 / 255.f },
};
static const float kConstant[UNITS][4] = {
    { 0.2f, 0.4f, 0.8f, 0.6f }, { 0.6f, 0.1f, 0.3f, 0.9f }, { 0.4f, 0.8f, 0.2f, 0.4f },
};
static const float kPrimary[4] = { 0.6f, 0.2f, 0.4f, 0.8f };

static unsigned seed = 1;
static unsigned any(unsigned count) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % count;
}

static float clamp(float value) {
    return value < 0 ? 0 : value > 1 ? 1 : value;
}

static float argument(const struct part *part, int i, int unit, int component, const float *previous) {
    GLenum source = part->source[i], operand = part->operand[i];
    static const float zero[4], one[4] = { 1, 1, 1, 1 };
    const float *color = source == GL_ZERO ? zero : source == GL_ONE ? one : source == GL_TEXTURE ? kTexture[unit]
        : source == GL_CONSTANT ? kConstant[unit] : source == GL_PRIMARY_COLOR ? kPrimary
        : source == GL_PREVIOUS ? previous : kTexture[source - GL_TEXTURE0];
    int of_alpha = operand == GL_SRC_ALPHA || operand == GL_ONE_MINUS_SRC_ALPHA;
    float value = color[of_alpha ? 3 : component];
    return operand == GL_ONE_MINUS_SRC_COLOR || operand == GL_ONE_MINUS_SRC_ALPHA ? 1 - value : value;
}

static float combined(const struct part *part, int unit, int component, const float *previous) {
    float a = argument(part, 0, unit, component, previous), b = argument(part, 1, unit, component, previous);
    float c = argument(part, 2, unit, component, previous), result = 0;
    switch (part->function) {
    case GL_REPLACE: result = a; break;
    case GL_MODULATE: result = a * b; break;
    case GL_ADD: result = a + b; break;
    case GL_ADD_SIGNED: result = a + b - 0.5f; break;
    case GL_INTERPOLATE: result = a * c + b * (1 - c); break;
    case GL_SUBTRACT: result = a - b; break;
    case GL_MODULATE_ADD_ATI: result = a * c + b; break;
    case GL_MODULATE_SIGNED_ADD_ATI: result = a * c + b - 0.5f; break;
    case GL_MODULATE_SUBTRACT_ATI: result = a * c - b; break;
    }
    return clamp(result * part->scale);
}

static void expect(const struct stage *stages, int count, float *color) {
    memcpy(color, kPrimary, sizeof(kPrimary));
    for (int unit = 0; unit < count; unit++) {
        float next[4];
        for (int i = 0; i < 4; i++)
            next[i] = combined(i < 3 ? &stages[unit].rgb : &stages[unit].alpha, unit, i, color);
        memcpy(color, next, sizeof(next));
    }
}

static void set(int unit, const struct stage *stage) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, (GLint) stage->rgb.function);
    glTexEnvf(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, (GLfloat) stage->alpha.function);
    for (int i = 0; i < 3; i++) {
        GLint source = (GLint) stage->rgb.source[i];
        GLfloat alpha = (GLfloat) stage->alpha.source[i];
        glTexEnviv(GL_TEXTURE_ENV, GL_SOURCE0_RGB + i, &source);
        glTexEnvfv(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA + i, &alpha);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB + i, (GLint) stage->rgb.operand[i]);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA + i, (GLint) stage->alpha.operand[i]);
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, stage->rgb.scale);
    glTexEnvi(GL_TEXTURE_ENV, GL_ALPHA_SCALE, stage->alpha.scale);
}

static int environmentIs(int unit, const struct stage *stage) {
    GLint value[2];
    GLfloat number;
    int same = 1;
    glActiveTexture(GL_TEXTURE0 + unit);
    glGetTexEnviv(GL_TEXTURE_ENV, GL_COMBINE_RGB, &value[0]);
    glGetTexEnvfv(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, &number);
    same &= value[0] == (GLint) stage->rgb.function && number == (GLfloat) stage->alpha.function;
    for (int i = 0; i < 3; i++) {
        glGetTexEnviv(GL_TEXTURE_ENV, GL_SOURCE0_RGB + i, &value[0]);
        glGetTexEnviv(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA + i, &value[1]);
        same &= value[0] == (GLint) stage->rgb.source[i] && value[1] == (GLint) stage->alpha.source[i];
        glGetTexEnviv(GL_TEXTURE_ENV, GL_OPERAND0_RGB + i, &value[0]);
        glGetTexEnviv(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA + i, &value[1]);
        same &= value[0] == (GLint) stage->rgb.operand[i] && value[1] == (GLint) stage->alpha.operand[i];
    }
    return same;
}

static void corner(float x, float y) {
    for (int i = 0; i < UNITS; i++)
        glMultiTexCoord2f(GL_TEXTURE0 + i, 0.5f, 0.5f);
    glVertex3f(x, y, -0.5f);
}

static void quad(void) {
    glBegin(GL_QUADS);
    corner(-1, -1);
    corner(1, -1);
    corner(1, 1);
    corner(-1, 1);
    glEnd();
}

static void arrays(void) {
    static const GLfloat positions[] = { -1, -1, -0.5f, 1, -1, -0.5f, -1, 1, -0.5f, 1, 1, -0.5f };
    glVertexPointer(3, GL_FLOAT, 0, positions);
    glEnableClientState(GL_VERTEX_ARRAY);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableClientState(GL_VERTEX_ARRAY);
}

static int drawnIs(const float *expected, const char *what) {
    GLubyte pixel[4];
    char text[256];
    int same = 1;
    glReadPixels(SIZE / 2, SIZE / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    for (int i = 0; i < 4; i++)
        same &= fabsf(pixel[i] - clamp(expected[i]) * 255) <= 2;
    snprintf(text, sizeof(text), "%s: drew %d %d %d %d, expected %.0f %.0f %.0f %.0f", what, pixel[0], pixel[1],
             pixel[2], pixel[3], expected[0] * 255, expected[1] * 255, expected[2] * 255, expected[3] * 255);
    check(same, text);
    glClear(GL_COLOR_BUFFER_BIT);
    return same;
}

static void setUp(void) {
    GLuint framebuffer, color, textures[UNITS];
    glGenFramebuffersEXT(1, &framebuffer);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
    glGenRenderbuffersEXT(1, &color);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, color);
    glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, SIZE, SIZE);
    glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, color);
    check(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT, "framebuffer");
    glViewport(0, 0, SIZE, SIZE);
    glGenTextures(UNITS, textures);
    for (int i = 0; i < UNITS; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_FLOAT, kTexture[i]);
        glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, kConstant[i]);
    }
    glColor4fv(kPrimary);
    glClear(GL_COLOR_BUFFER_BIT);
}

static void enableUnits(int count) {
    for (int i = 0; i < UNITS; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        (i < count ? glEnable : glDisable)(GL_TEXTURE_2D);
    }
}

static const GLenum kFunctions[] = {
    GL_MODULATE_ADD_ATI, GL_MODULATE_SIGNED_ADD_ATI, GL_MODULATE_SUBTRACT_ATI,
    GL_REPLACE, GL_MODULATE, GL_ADD, GL_ADD_SIGNED, GL_INTERPOLATE, GL_SUBTRACT,
};
static const GLenum kSources[] = {
    GL_ZERO, GL_ONE, GL_TEXTURE, GL_CONSTANT, GL_PRIMARY_COLOR, GL_PREVIOUS, GL_TEXTURE0, GL_TEXTURE1, GL_TEXTURE2,
};
static const GLenum kOperands[] = {
    GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR,
};

static struct part somePart(int alpha, int units, int functions) {
    struct part part;
    part.function = kFunctions[any((unsigned) functions)];
    for (int i = 0; i < 3; i++) {
        part.source[i] = kSources[any(6 + (unsigned) units)];
        part.operand[i] = kOperands[any(alpha ? 2 : 4)];
    }
    part.scale = 1 << any(3);
    return part;
}

static void testEverySingleStage(void) {
    static const struct part keep = { GL_REPLACE, { GL_PREVIOUS, GL_ZERO, GL_ZERO },
                                      { GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA }, 1 };
    enableUnits(1);
    for (int function = 0; function < 3; function++) {
        for (int position = 0; position < 3; position++) {
            for (int source = 0; source < 7; source++) {
                for (int operand = 0; operand < 4; operand++) {
                    struct stage stage = { { kFunctions[function], { GL_TEXTURE, GL_CONSTANT, GL_PRIMARY_COLOR },
                                             { GL_SRC_COLOR, GL_SRC_COLOR, GL_SRC_COLOR }, 1 << (source % 3) }, keep };
                    float expected[4];
                    char what[128];
                    stage.rgb.source[position] = kSources[source];
                    stage.rgb.operand[position] = kOperands[operand];
                    if (operand < 2) {
                        stage.alpha = stage.rgb;
                        for (int i = 0; i < 3; i++)
                            if (i != position)
                                stage.alpha.operand[i] = GL_SRC_ALPHA;
                    }
                    set(0, &stage);
                    quad();
                    expect(&stage, 1, expected);
                    snprintf(what, sizeof(what), "function %x, argument %d of source %x, operand %x",
                             kFunctions[function], position, kSources[source], kOperands[operand]);
                    drawnIs(expected, what);
                }
            }
        }
    }
}

static void testStages(void) {
    for (int round = 0; round < 1500; round++) {
        int units = 1 + round % UNITS;
        struct stage stages[UNITS];
        float expected[4];
        char what[64];
        enableUnits(units);
        for (int i = 0; i < units; i++) {
            stages[i].rgb = somePart(0, units, 9);
            stages[i].alpha = somePart(1, units, 9);
            set(i, &stages[i]);
        }
        int same = 1;
        for (int i = 0; i < units; i++)
            same &= environmentIs(i, &stages[i]);
        snprintf(what, sizeof(what), "round %d of %d stages, glGetTexEnv", round, units);
        check(same, what);
        (round & 1 ? arrays : quad)();
        expect(stages, units, expected);
        snprintf(what, sizeof(what), "round %d of %d stages", round, units);
        drawnIs(expected, what);
    }
}

static const struct stage kAdd = {
    { GL_MODULATE_ADD_ATI, { GL_TEXTURE, GL_CONSTANT, GL_PRIMARY_COLOR }, { GL_SRC_COLOR, GL_SRC_COLOR, GL_SRC_COLOR }, 1 },
    { GL_MODULATE_SUBTRACT_ATI, { GL_ONE, GL_CONSTANT, GL_PRIMARY_COLOR }, { GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA }, 1 },
};
static const struct stage kPlain = {
    { GL_MODULATE, { GL_TEXTURE, GL_PREVIOUS, GL_CONSTANT }, { GL_SRC_COLOR, GL_SRC_COLOR, GL_SRC_ALPHA }, 1 },
    { GL_MODULATE, { GL_TEXTURE, GL_PREVIOUS, GL_CONSTANT }, { GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA }, 1 },
};

static void testState(CGLContextObj context, CGLPixelFormatObj format) {
    float add[4], plain[4], expected[4];
    expect(&kAdd, 1, add);
    expect(&kPlain, 1, plain);
    enableUnits(1);
    set(0, &kAdd);

    glPushAttrib(GL_TEXTURE_BIT);
    set(0, &kPlain);
    quad();
    drawnIs(plain, "inside glPushAttrib");
    glPopAttrib();
    check(environmentIs(0, &kAdd), "glGetTexEnv after glPopAttrib");
    quad();
    drawnIs(add, "after glPopAttrib");

    GLuint list = glGenLists(2);
    glNewList(list, GL_COMPILE);
    set(0, &kAdd);
    glEndList();
    glNewList(list + 1, GL_COMPILE);
    quad();
    glEndList();
    set(0, &kPlain);
    glCallList(list);
    check(environmentIs(0, &kAdd), "glGetTexEnv after a display list");
    glCallList(list + 1);
    drawnIs(add, "a display list that draws");
    set(0, &kPlain);
    glCallList(list + 1);
    drawnIs(plain, "the same list without the mode");

    // the program's own fragment program, and what it can see of the state
    static const char text[] = "!!ARBfp1.0\nMOV result.color, { 0.2, 0.4, 0.6, 0.8 };\nEND\n";
    static const float constant[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
    GLint bound = 0;
    glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, 1);
    glProgramStringARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, sizeof(text) - 1, text);
    set(0, &kAdd);
    quad();
    drawnIs(add, "with a fragment program bound and disabled");
    glGetProgramivARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_BINDING_ARB, &bound);
    check(bound == 1 && !glIsEnabled(GL_FRAGMENT_PROGRAM_ARB), "the fragment program state after drawing");
    glEnable(GL_FRAGMENT_PROGRAM_ARB);
    quad();
    drawnIs(constant, "with a fragment program enabled");
    glDisable(GL_FRAGMENT_PROGRAM_ARB);

    glEnable(GL_COLOR_SUM);
    glSecondaryColor3f(0.1f, 0.2f, 0.05f);
    quad();
    memcpy(expected, add, sizeof(expected));
    expected[0] = clamp(add[0] + 0.1f);
    expected[1] = clamp(add[1] + 0.2f);
    expected[2] = clamp(add[2] + 0.05f);
    drawnIs(expected, "with GL_COLOR_SUM");
    glDisable(GL_COLOR_SUM);

    static const GLfloat fog[4] = { 0, 1, 0, 1 };
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 0);
    glFogf(GL_FOG_END, 1);
    glFogfv(GL_FOG_COLOR, fog);
    glEnable(GL_FOG);
    quad();
    for (int i = 0; i < 3; i++)
        expected[i] = 0.5f * add[i] + 0.5f * fog[i];
    drawnIs(expected, "with GL_FOG");
    glDisable(GL_FOG);

    // a stage of another mode after it, with a texture that has no alpha
    static const GLubyte rgb[4] = { 51, 102, 204, 0 };
    GLuint texture;
    enableUnits(2);
    glActiveTexture(GL_TEXTURE1);
    glPushAttrib(GL_TEXTURE_BIT);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgb);
    static const struct { GLenum mode; const char *name; } modes[] = {
        { GL_MODULATE, "GL_MODULATE" }, { GL_REPLACE, "GL_REPLACE" }, { GL_ADD, "GL_ADD" }, { GL_BLEND, "GL_BLEND" },
        { GL_DECAL, "GL_DECAL" },
    };
    for (size_t m = 0; m < sizeof(modes) / sizeof(modes[0]); m++) {
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, (GLint) modes[m].mode);
        quad();
        expected[3] = add[3];
        for (int i = 0; i < 3; i++) {
            float c = rgb[i] / 255.f;
            expected[i] = modes[m].mode == GL_MODULATE ? add[i] * c : modes[m].mode == GL_ADD ? clamp(add[i] + c)
                : modes[m].mode == GL_BLEND ? add[i] * (1 - c) + kConstant[1][i] * c : c;
        }
        drawnIs(expected, modes[m].name);
    }
    glPopAttrib();
    glDeleteTextures(1, &texture);

    // a rectangle texture wins over a 2D one
    GLuint rectangle;
    enableUnits(1);
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &rectangle);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, rectangle);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgb);
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    quad();
    for (int i = 0; i < 3; i++)
        expected[i] = clamp(rgb[i] / 255.f * kPrimary[i] + kConstant[0][i]);
    drawnIs(expected, "a rectangle texture");
    glDisable(GL_TEXTURE_RECTANGLE_EXT);

    // another context of the share group has a texture environment of its own
    CGLContextObj other = NULL;
    check(CGLCreateContext(format, context, &other) == kCGLNoError, "shared context");
    CGLSetCurrentContext(other);
    setUp();
    enableUnits(1);
    set(0, &kPlain);
    quad();
    drawnIs(plain, "a shared context");
    CGLSetCurrentContext(context);
    check(environmentIs(0, &kAdd), "glGetTexEnv with a shared context");
    quad();
    drawnIs(add, "after drawing in a shared context");
    CGLSetCurrentContext(other);
    set(0, &kAdd);
    quad();
    drawnIs(add, "the mode in a shared context");
    CGLSetCurrentContext(context);
    CGLReleaseContext(other);
    quad();
    drawnIs(add, "after the shared context is gone");
}

int main(void) {
    static const CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, 24, kCGLPFAAlphaSize, 8, 0 };
    CGLPixelFormatObj format = NULL;
    CGLContextObj context = NULL;
    GLint count = 0;
    if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || format == NULL
        || CGLCreateContext(format, NULL, &context) != kCGLNoError) {
        printf("no OpenGL context\n");
        return 1;
    }
    CGLSetCurrentContext(context);
    printf("%s, %s\n", (const char *) glGetString(GL_RENDERER), (const char *) glGetString(GL_VERSION));
    const char *extensions = (const char *) glGetString(GL_EXTENSIONS);
    check(strstr(extensions, "GL_EXT_texture_rectangle") != NULL, "GL_EXT_texture_rectangle is listed");
    if (strstr(extensions, "GL_ATI_texture_env_combine3") == NULL) {
        printf("SKIP: GL_ATI_texture_env_combine3 is not listed\n");
        return failures != 0;
    }
    setUp();
    testEverySingleStage();
    testStages();
    testState(context, format);
    check(glGetError() == GL_NO_ERROR, "glGetError");
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, 0x8747);
    check(glGetError() == GL_INVALID_ENUM, "GL_INVALID_ENUM for an unknown function");
    printf("%d checks, %d failures\n", checks, failures);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(context);
    CGLReleasePixelFormat(format);
    return failures != 0;
}
