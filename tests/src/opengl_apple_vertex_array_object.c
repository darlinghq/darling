// Copyright (C) 2026 Lubos Dolezel
//
// GL_APPLE_vertex_array_object: array objects made with glGenVertexArraysAPPLE record the vertex arrays set while they
// are bound, and binding one draws its own arrays. Expected values observed on macOS 10.14.4 (Apple Software Renderer).
// Draws into a framebuffer object, so no window is needed.
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
static const float left[]  = { -1,-1, -0.1f,-1, -1, 1,   -0.1f,-1, -0.1f, 1, -1, 1 };
static const float right[] = {  0.1f,-1, 1,-1, 0.1f, 1,   1,-1, 1, 1, 0.1f, 1 };
static int state_checks(CGLPixelFormatObj format, CGLContextObj ctx);
static int indexed_colors(void) {
    static const GLfloat rgb[][9] = {
        {1, 0, 0, 1, 0, 0, 1, 0, 0},
        {0, 1, 0, 0, 1, 0, 0, 1, 0},
        {0, 0, 1, 0, 0, 1, 0, 0, 1},
    };
    static const GLuint indices[] = {0, 1, 2};
    static const GLfloat points[] = {-1, -1, 3, -1, -1, 3};
    GLuint arrays[3] = {0}, buffers[3] = {0};
    glGenVertexArraysAPPLE(2, arrays + 1);
    glGenBuffers(3, buffers);
    for (unsigned i = 0; i < 3; i++) {
        glBindVertexArrayAPPLE(arrays[i]);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[i]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
        glColorPointer(3, GL_FLOAT, 0, rgb[i]);
        glVertexPointer(2, GL_FLOAT, 0, points);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_VERTEX_ARRAY);
    }
    int failed = 0;
    for (unsigned i = 0; i < 6; i++) {
        unsigned index = i % 3;
        glBindVertexArrayAPPLE(arrays[index]);
        GLint ebo = 0;
        glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &ebo);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawElements(GL_TRIANGLES, 3, GL_UNSIGNED_INT, NULL);
        GLubyte rgba[4] = {0};
        glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        if ((GLuint) ebo != buffers[index] || rgba[index] != 255 || glGetError() != GL_NO_ERROR) {
            printf("FAIL object %u EBO %d, color %u/%u/%u, expected EBO %u and channel %u at 255\n",
                   index, ebo, rgba[0], rgba[1], rgba[2], buffers[index], index);
            failed++;
        }
    }
    glDeleteVertexArraysAPPLE(2, arrays + 1);
    glDeleteBuffers(3, buffers);
    return failed;
}

int main(void) {
	CGLPixelFormatAttribute attrs[] = { kCGLPFAColorSize, (CGLPixelFormatAttribute) 24, (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj pf; GLint n; CGLContextObj ctx;
	if (CGLChoosePixelFormat(attrs, &pf, &n) || CGLCreateContext(pf, NULL, &ctx) || CGLSetCurrentContext(ctx)) { printf("SKIP no OpenGL context\n"); return 0; }
	GLuint a = 77, b = 77; glGenVertexArraysAPPLE(1, &a); glGenVertexArraysAPPLE(1, &b);
	int failures = 0;
	if (!(a != 0 && b != 0 && a != 77 && b != 77 && a != b && !glIsVertexArrayAPPLE(a) && glGetError() == GL_NO_ERROR)) { printf("FAIL array object names %u %u\n", a, b); failures++; }
	glBindVertexArrayAPPLE(a); glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2, GL_FLOAT, 0, left);
	glBindVertexArrayAPPLE(b); glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2, GL_FLOAT, 0, right);
	if (!glIsVertexArrayAPPLE(a) || !glIsVertexArrayAPPLE(b)) { printf("FAIL bound array objects do not exist\n"); failures++; }
	GLuint fbo, tex; glGenFramebuffersEXT(1, &fbo); glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo); glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, tex, 0);
	glViewport(0, 0, 16, 16); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
	glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
	glBindVertexArrayAPPLE(a); glColor3f(1, 0, 0); glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArrayAPPLE(b); glColor3f(0, 1, 0); glDrawArrays(GL_TRIANGLES, 0, 6);
	unsigned char l[4], r[4]; glReadPixels(3, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, l); glReadPixels(12, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, r);
	if (!(l[0] > 200 && l[1] < 50 && r[1] > 200 && r[0] < 50 && glGetError() == GL_NO_ERROR)) {
		printf("FAIL left pixel %02x%02x%02x, right pixel %02x%02x%02x\n", l[0], l[1], l[2], r[0], r[1], r[2]);
		failures++;
	}
	glDeleteVertexArraysAPPLE(1, &a);
	if (glIsVertexArrayAPPLE(a)) { printf("FAIL deleted array object still exists\n"); failures++; }
	failures += indexed_colors();
	failures += state_checks(pf, ctx);
	printf(failures ? "FAILED %d checks\n" : "PASS opengl_apple_vertex_array_object\n", failures);
	return failures != 0;
}

static int mismatches;

static void expect(const char *what, unsigned long got, unsigned long wanted) {
    if (got != wanted) {
        printf("FAIL %s: got %#lx, expected %#lx\n", what, got, wanted);
        mismatches++;
    }
}

static void integer(GLenum pname, GLint wanted) {
    GLint got = -1;
    char label[32];
    snprintf(label, sizeof(label), "state %#x", pname);
    glGetIntegerv(pname, &got);
    expect(label, got, wanted);
}

static void array(GLenum cap, GLenum pname, const void *wanted) {
    void *got = NULL;
    glGetPointerv(pname, &got);
    expect("array enabled", glIsEnabled(cap), GL_TRUE);
    expect("array pointer", (unsigned long) got, (unsigned long) wanted);
}

#include <OpenGL/CGLMacro.h>

static int state_checks(CGLPixelFormatObj format, CGLContextObj cgl_ctx) {
    GLuint names[2] = {0, 0}, buffers[3] = {0, 0, 0};
    glGenVertexArraysAPPLE(-1, names);
    expect("negative VAO generation count", glGetError(), GL_INVALID_VALUE);
    glDeleteVertexArraysAPPLE(-1, names);
    expect("negative VAO deletion count", glGetError(), GL_INVALID_VALUE);
    glGenVertexArraysAPPLE(2, names);
    glGenBuffersARB(3, buffers);
    glBindVertexArrayAPPLE(0);
    glBindBufferARB(GL_ELEMENT_ARRAY_BUFFER, buffers[0]);
    glVertexPointer(2, GL_FLOAT, 0, left);
    glBindVertexArrayAPPLE(names[0]);
    integer(GL_VERTEX_ARRAY_SIZE, 4);
    expect("fresh vertex enable", glIsEnabled(GL_VERTEX_ARRAY), GL_FALSE);
    integer(GL_ELEMENT_ARRAY_BUFFER_BINDING, 0);
    glBindBufferARB(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
    glVertexPointer(2, GL_FLOAT, 0, right);
    glNormalPointer(GL_FLOAT, 0, right);
    glColorPointer(3, GL_FLOAT, 0, right);
    glIndexPointer(GL_FLOAT, 0, right);
    glEdgeFlagPointer(0, right);
    glSecondaryColorPointerEXT(3, GL_FLOAT, 0, right);
    glFogCoordPointerEXT(GL_FLOAT, 0, right);
    glClientActiveTextureARB(GL_TEXTURE1);
    glTexCoordPointer(2, GL_FLOAT, 0, right);
    glVertexAttribPointerARB(5, 2, GL_FLOAT, GL_TRUE, 0, right);
    glEnableVertexAttribArrayARB(5);
    const GLenum caps[] = { GL_VERTEX_ARRAY, GL_NORMAL_ARRAY, GL_COLOR_ARRAY, GL_INDEX_ARRAY,
        GL_EDGE_FLAG_ARRAY, GL_SECONDARY_COLOR_ARRAY, GL_FOG_COORD_ARRAY, GL_TEXTURE_COORD_ARRAY };
    const GLenum pointers[] = { GL_VERTEX_ARRAY_POINTER, GL_NORMAL_ARRAY_POINTER, GL_COLOR_ARRAY_POINTER,
        GL_INDEX_ARRAY_POINTER, GL_EDGE_FLAG_ARRAY_POINTER, GL_SECONDARY_COLOR_ARRAY_POINTER,
        GL_FOG_COORD_ARRAY_POINTER, GL_TEXTURE_COORD_ARRAY_POINTER };
    for (unsigned i = 0; i < sizeof(caps) / sizeof(*caps); i++)
        glEnableClientState(caps[i]);
    glBindVertexArrayAPPLE(names[1]);
    glInterleavedArrays(GL_V3F, 0, right);
    glBindBufferARB(GL_ELEMENT_ARRAY_BUFFER, buffers[2]);
    glBindVertexArrayAPPLE(0);
    integer(GL_ELEMENT_ARRAY_BUFFER_BINDING, buffers[0]);
    glBindVertexArrayAPPLE(names[1]);
    integer(GL_ELEMENT_ARRAY_BUFFER_BINDING, buffers[2]);
    array(GL_VERTEX_ARRAY, GL_VERTEX_ARRAY_POINTER, right);
    integer(GL_VERTEX_ARRAY_STRIDE, 3 * sizeof(GLfloat));
    glBindVertexArrayAPPLE(names[0]);
    integer(GL_ELEMENT_ARRAY_BUFFER_BINDING, buffers[1]);
    GLfloat float_binding = 0;
    GLdouble double_binding = 0;
    GLboolean boolean_binding = GL_FALSE;
    glGetFloatv(GL_VERTEX_ARRAY_BINDING_APPLE, &float_binding);
    glGetDoublev(GL_VERTEX_ARRAY_BINDING_APPLE, &double_binding);
    glGetBooleanv(GL_VERTEX_ARRAY_BINDING_APPLE, &boolean_binding);
    expect("VAO float binding", float_binding, names[0]);
    expect("VAO double binding", double_binding, names[0]);
    expect("VAO boolean binding", boolean_binding, GL_TRUE);
    integer(GL_CLIENT_ACTIVE_TEXTURE, GL_TEXTURE1);
    for (unsigned i = 0; i < sizeof(caps) / sizeof(*caps); i++)
        array(caps[i], pointers[i], right);
    GLint enabled = 0;
    glGetVertexAttribivARB(5, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
    expect("generic attribute enabled", enabled, GL_TRUE);

    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glDeleteVertexArraysAPPLE(1, names);
    integer(GL_VERTEX_ARRAY_BINDING_APPLE, 0);
    glBindVertexArrayAPPLE(777);
    expect("unused name becomes object", glIsVertexArrayAPPLE(777), GL_TRUE);
    glPopClientAttrib();
    integer(GL_VERTEX_ARRAY_BINDING_APPLE, names[0]);
    array(GL_VERTEX_ARRAY, GL_VERTEX_ARRAY_POINTER, right);
    glBegin(GL_POINTS);
    glBindVertexArrayAPPLE(777);
    glEnd();
    expect("bind during Begin", glGetError(), GL_INVALID_OPERATION);
    integer(GL_VERTEX_ARRAY_BINDING_APPLE, names[0]);
    expect("state checks error", glGetError(), GL_NO_ERROR);

    CGLContextObj first = cgl_ctx;
    CGLContextObj second, unrelated;
    if (CGLCreateContext(format, first, &second) || CGLCreateContext(format, NULL, &unrelated)) {
        puts("FAIL could not create comparison contexts");
        return mismatches + 1;
    }
    cgl_ctx = unrelated;
    expect("switch context", CGLSetCurrentContext(cgl_ctx), kCGLNoError);
    expect("unrelated name", glIsVertexArrayAPPLE(names[0]), GL_FALSE);
    integer(GL_VERTEX_ARRAY_BINDING_APPLE, 0);
    glVertexPointer(2, GL_FLOAT, 0, left);
    glEnableClientState(GL_VERTEX_ARRAY);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glVertexPointer(2, GL_FLOAT, 0, right);
    glBindVertexArrayAPPLE(777);
    glPopClientAttrib();
    integer(GL_VERTEX_ARRAY_BINDING_APPLE, 0);
    array(GL_VERTEX_ARRAY, GL_VERTEX_ARRAY_POINTER, left);
    cgl_ctx = second;
    expect("switch context", CGLSetCurrentContext(cgl_ctx), kCGLNoError);
    expect("shared name", glIsVertexArrayAPPLE(names[0]), GL_TRUE);
    glDeleteVertexArraysAPPLE(1, names);
    cgl_ctx = first;
    expect("switch context", CGLSetCurrentContext(cgl_ctx), kCGLNoError);
    integer(GL_VERTEX_ARRAY_BINDING_APPLE, names[0]);
    expect("shared name released", glIsVertexArrayAPPLE(names[0]), GL_FALSE);
    array(GL_VERTEX_ARRAY, GL_VERTEX_ARRAY_POINTER, right);
    glBindVertexArrayAPPLE(names[0]);
    expect("reused name is fresh", glIsEnabled(GL_VERTEX_ARRAY), GL_FALSE);

    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glVertexPointer(2, GL_FLOAT, 0, (const void *) 4);
    glEnableClientState(GL_VERTEX_ARRAY);
    glBindVertexArrayAPPLE(0);
    glDeleteBuffers(1, &buffers[1]);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glBindVertexArrayAPPLE(names[0]);
    integer(GL_VERTEX_ARRAY_BUFFER_BINDING, 0);
    expect("deleted buffer disables inactive array", glIsEnabled(GL_VERTEX_ARRAY), GL_FALSE);

    CGLReleaseContext(unrelated);
    CGLReleaseContext(second);
    return mismatches;
}
