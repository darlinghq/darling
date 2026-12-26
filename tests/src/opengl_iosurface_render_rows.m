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

/*
 * A texture specified from a surface with CGLTexImageIOSurface2D has the
 * surface as its storage, whatever the surface's row length: what is drawn
 * into it and flushed is in the surface's memory. Surfaces of several widths
 * are used, so that their rows are aligned to 256, 128 and 64 bytes.
 * Specifying such a texture leaves the context's state and its error flag as
 * they were.
 *
 * Needs OpenGL (a display on Darling). No ARC.
 */
#define GL_GLEXT_PROTOTYPES 1
#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <OpenGL/CGLIOSurface.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#import <OpenGL/glext.h>
#include <stdio.h>

#define HEIGHT 64

static IOSurfaceRef createSurface(int width)
{
	NSDictionary *properties = [NSDictionary dictionaryWithObjectsAndKeys:
		[NSNumber numberWithInt: width], (NSString *) kIOSurfaceWidth,
		[NSNumber numberWithInt: HEIGHT], (NSString *) kIOSurfaceHeight,
		[NSNumber numberWithInt: 4], (NSString *) kIOSurfaceBytesPerElement,
		[NSNumber numberWithUnsignedInt: 'BGRA'], (NSString *) kIOSurfacePixelFormat, nil];
	return IOSurfaceCreate((CFDictionaryRef) properties);
}

// The first texture of a row length is where the framework may have to try
// what the driver can do, so this comes before the others.
static int checkStateKept(CGLContextObj context)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	IOSurfaceRef surface = createSurface(200);
	GLuint textures[2] = { 0, 0 }, framebuffer = 0;
	GLint texture = 0, bound = 0;
	GLfloat color[4] = { 0, 0, 0, 0 };

	glGenTextures(2, textures);
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glBindTexture(GL_TEXTURE_2D, textures[0]);
	glClearColor(0.25f, 0.5f, 0.75f, 1.0f);
	glEnable(GL_SCISSOR_TEST);
	glScissor(1, 2, 3, 4);
	glEnable(0xffff); // leaves GL_INVALID_ENUM pending
	CGLError error = CGLTexImageIOSurface2D(context, GL_TEXTURE_2D, GL_RGBA8, 200, HEIGHT,
		GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0);

	GLenum first = glGetError(), second = glGetError();
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
	glGetFloatv(GL_COLOR_CLEAR_VALUE, color);
	int ok = error == kCGLNoError && CGLGetCurrentContext() == context && first == GL_INVALID_ENUM &&
		second == GL_NO_ERROR && texture == (GLint) textures[0] && bound == (GLint) framebuffer &&
		color[0] == 0.25f && color[1] == 0.5f && color[2] == 0.75f && glIsEnabled(GL_SCISSOR_TEST);
	if (!ok)
		printf("FAIL: state after CGLTexImageIOSurface2D: %d, errors 0x%x 0x%x, texture %d, framebuffer %d\n",
			error, first, second, texture, bound);

	glDisable(GL_SCISSOR_TEST);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glDeleteFramebuffers(1, &framebuffer);
	glDeleteTextures(2, textures);
	CFRelease(surface);
	[pool release];
	return ok;
}

static int checkWidth(CGLContextObj context, int width)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	IOSurfaceRef surface = createSurface(width);
	GLuint texture = 0, framebuffer = 0;
	int ok = 0;

	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	CGLError error = CGLTexImageIOSurface2D(context, GL_TEXTURE_2D, GL_RGBA8, width, HEIGHT,
		GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
	if (error == kCGLNoError && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
		glClearColor(1, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glFlush();
		if (IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess) {
			size_t row = IOSurfaceGetBytesPerRow(surface);
			const unsigned char *memory = IOSurfaceGetBaseAddress(surface);
			const uint32_t *first = (const uint32_t *) memory;
			const uint32_t *last = (const uint32_t *) (memory + row * (HEIGHT - 1)) + width - 1;

			ok = *first == 0xffff0000 && *last == 0xffff0000;
			printf("width %d, %zu bytes per row: %08x %08x\n", width, row, *first, *last);
			IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
		}
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteFramebuffers(1, &framebuffer);
	glDeleteTextures(1, &texture);
	CFRelease(surface);
	[pool release];
	if (!ok)
		printf("FAIL: drawing into a surface %d pixels wide did not reach its memory\n", width);
	return ok;
}

int main(void)
{
	static const int widths[] = { 192, 200, 208, 224, 256, 300 };
	CGLPixelFormatAttribute attributes[] = { 0 };
	CGLPixelFormatObj pixelFormat = NULL;
	CGLContextObj context = NULL;
	GLint screens = 0;
	int failures = 0;

	if (CGLChoosePixelFormat(attributes, &pixelFormat, &screens) != kCGLNoError || pixelFormat == NULL ||
		CGLCreateContext(pixelFormat, NULL, &context) != kCGLNoError)
	{
		printf("FAIL: no OpenGL context\n");
		return 1;
	}
	CGLSetCurrentContext(context);
	printf("renderer: %s\n", glGetString(GL_RENDERER));
	failures += !checkStateKept(context);
	for (size_t i = 0; i < sizeof(widths) / sizeof(widths[0]); i++)
		failures += !checkWidth(context, widths[i]);
	CGLSetCurrentContext(NULL);
	printf("%s\n", failures == 0 ? "PASSED" : "FAILED");
	return failures != 0;
}
