/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// What QuartzCore asks before it shares objects with the host's OpenGL (our own
// _CGLHostHasExtension, not an Apple API): the answer is the host's, the same in
// a legacy and a core context, whose extension strings name none of the sharing
// extensions.

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>
#include <string.h>

extern int _CGLHostHasExtension(const char *name);

static int failures;

#define CHECK(condition) do { \
	if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } \
} while (0)

static CGLContextObj makeContext(CGLOpenGLProfile profile)
{
	CGLPixelFormatAttribute attributes[] = {
		kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute) profile, (CGLPixelFormatAttribute) 0
	};
	CGLPixelFormatObj format = NULL;
	GLint count = 0;
	CGLContextObj context = NULL;
	if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || !format)
		return NULL;
	CGLCreateContext(format, NULL, &context);
	CGLDestroyPixelFormat(format);
	return context;
}

int main(void)
{
	static const char *const names[] = {
		"GL_EXT_memory_object", "GL_EXT_memory_object_fd", "GL_EXT_semaphore_fd"
	};
	CHECK(_CGLHostHasExtension("GL_EXT_memory_object") == -1); // no context

	CGLContextObj legacy = makeContext(kCGLOGLPVersion_Legacy);
	CGLContextObj core = makeContext(kCGLOGLPVersion_3_2_Core);
	CHECK(legacy != NULL && core != NULL);
	if (!legacy || !core)
		return 1;

	int answers[3];
	CHECK(CGLSetCurrentContext(core) == kCGLNoError);
	for (int i = 0; i < 3; i++) {
		answers[i] = _CGLHostHasExtension(names[i]);
		CHECK(answers[i] == 0 || answers[i] == 1);
		printf("%s: %d\n", names[i], answers[i]);
	}
	CHECK(_CGLHostHasExtension("GL_EXT_no_such_extension") == 0);
	CHECK(glGetError() == GL_NO_ERROR);

	CHECK(CGLSetCurrentContext(legacy) == kCGLNoError);
	for (int i = 0; i < 3; i++)
		CHECK(_CGLHostHasExtension(names[i]) == answers[i]);
	CHECK(_CGLHostHasExtension("GL_EXT_no_such_extension") == 0);
	CHECK(glGetError() == GL_NO_ERROR);

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(legacy);
	CGLDestroyContext(core);
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures ? 1 : 0;
}
