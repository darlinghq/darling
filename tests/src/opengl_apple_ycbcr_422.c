/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

/*
 * GL_APPLE_ycbcr_422 (https://registry.khronos.org/OpenGL/extensions/APPLE/APPLE_ycbcr_422.txt): glTexImage2D and
 * glTexSubImage2D take GL_YCBCR_422_APPLE pixels of both types, with the pixel store state applied, into 2D and
 * rectangle textures. Known colours are uploaded and read back as BGRA.
 */

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define WIDTH 8
#define HEIGHT 4

/* BT.601 studio range: the colours, and the R'G'B' they stand for. Each row of the image is one of them. */
static const struct { int y, cb, cr, r, g, b; } colours[HEIGHT] = {
	{ 81, 90, 240, 255, 0, 0 },
	{ 145, 54, 34, 0, 255, 0 },
	{ 41, 240, 110, 0, 0, 255 },
	{ 180, 128, 128, 191, 191, 191 },
};

static unsigned short word(int x, int row, GLenum type)
{
	int y = colours[row].y, c = x % 2 ? colours[row].cr : colours[row].cb;
	return type == GL_UNSIGNED_SHORT_8_8_APPLE ? (unsigned short) (y << 8 | c) : (unsigned short) (c << 8 | y);
}

/* The texture holds colour (first + row) % HEIGHT in each row, in the width x height texels at x0, y0. */
static void check(GLenum target, int x0, int y0, int width, int height, int first, int line)
{
	static unsigned char out[64 * 64 * 4];
	int texWidth = 0, x, y, bad = 0;

	glGetTexLevelParameteriv(target, 0, GL_TEXTURE_WIDTH, &texWidth);
	memset(out, 0x55, sizeof(out));
	glGetTexImage(target, 0, GL_BGRA, GL_UNSIGNED_BYTE, out);
	if (glGetError() != GL_NO_ERROR || texWidth <= 0 || texWidth > 64) {
		printf("FAIL %d: texture not read back (width %d)\n", line, texWidth);
		g_failures++;
		return;
	}
	for (y = 0; y < height; y++) {
		for (x = 0; x < width; x++) {
			const unsigned char *p = out + ((size_t) (y0 + y) * texWidth + x0 + x) * 4;
			int row = (first + y) % HEIGHT;
			if (abs(p[2] - colours[row].r) > 2 || abs(p[1] - colours[row].g) > 2 || abs(p[0] - colours[row].b) > 2) {
				if (!bad++)
					printf("FAIL %d: texel %d,%d is %d %d %d, want %d %d %d\n", line, x0 + x, y0 + y, p[2], p[1],
						p[0], colours[row].r, colours[row].g, colours[row].b);
			}
		}
	}
	g_failures += bad != 0;
}
#define CHECK_TEXELS(target, x0, y0, width, height, first) check(target, x0, y0, width, height, first, __LINE__)

static void run(GLenum target, GLenum type)
{
	unsigned short image[HEIGHT][WIDTH], padded[2 + HEIGHT][WIDTH + 4], swapped[HEIGHT][WIDTH];
	GLuint texture, buffer;
	int x, y;

	for (y = 0; y < HEIGHT; y++) {
		for (x = 0; x < WIDTH; x++) {
			image[y][x] = word(x, y, type);
			swapped[y][x] = (unsigned short) (image[y][x] << 8 | image[y][x] >> 8);
		}
	}
	memset(padded, 0, sizeof(padded));
	for (y = 0; y < HEIGHT; y++)
		for (x = 0; x < WIDTH; x++)
			padded[2 + y][3 + x] = image[y][x];

	glGenTextures(1, &texture);
	glBindTexture(target, texture);

	/* client storage is the way video players upload these */
	glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_TRUE);
	CHECK(glGetError() == GL_NO_ERROR);
	glTexImage2D(target, 0, GL_RGB, WIDTH, HEIGHT, 0, GL_YCBCR_422_APPLE, type, image);
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK_TEXELS(target, 0, 0, WIDTH, HEIGHT, 0);
	glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_FALSE);

	/* allocated without data, then filled; then a part of it replaced from a row further down the image */
	glTexImage2D(target, 0, GL_RGBA, WIDTH, HEIGHT, 0, GL_YCBCR_422_APPLE, type, NULL);
	CHECK(glGetError() == GL_NO_ERROR);
	glTexSubImage2D(target, 0, 0, 0, WIDTH, HEIGHT, GL_YCBCR_422_APPLE, type, image);
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK_TEXELS(target, 0, 0, WIDTH, HEIGHT, 0);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, WIDTH);
	glTexSubImage2D(target, 0, 2, 0, 4, 2, GL_YCBCR_422_APPLE, type, image[2]);
	CHECK(glGetError() == GL_NO_ERROR);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	CHECK_TEXELS(target, 2, 0, 4, 2, 2);
	CHECK_TEXELS(target, 0, 0, 2, HEIGHT, 0);
	CHECK_TEXELS(target, 6, 0, 2, HEIGHT, 0);

	/* row length, skipped rows and pixels, and an alignment that the rows do not meet by themselves */
	glPixelStorei(GL_UNPACK_ROW_LENGTH, WIDTH + 3);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 2);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 3);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
	{
		/* rows of WIDTH + 3 pixels, padded to 8 bytes: WIDTH + 4 pixels */
		glTexImage2D(target, 0, GL_RGB, WIDTH, HEIGHT, 0, GL_YCBCR_422_APPLE, type, padded);
		CHECK(glGetError() == GL_NO_ERROR);
		CHECK_TEXELS(target, 0, 0, WIDTH, HEIGHT, 0);
	}
	{
		GLint value = 0;
		glGetIntegerv(GL_UNPACK_ROW_LENGTH, &value);
		CHECK(value == WIDTH + 3);
		glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &value);
		CHECK(value == 3);
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &value);
		CHECK(value == 8);
	}
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	glPixelStorei(GL_UNPACK_SWAP_BYTES, GL_TRUE);
	glTexImage2D(target, 0, GL_RGB, WIDTH, HEIGHT, 0, GL_YCBCR_422_APPLE, type, swapped);
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK_TEXELS(target, 0, 0, WIDTH, HEIGHT, 0);
	glPixelStorei(GL_UNPACK_SWAP_BYTES, GL_FALSE);

	glGenBuffers(1, &buffer);
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
	glBufferData(GL_PIXEL_UNPACK_BUFFER, sizeof(image), image, GL_STREAM_DRAW);
	glTexImage2D(target, 0, GL_RGB, WIDTH, HEIGHT, 0, GL_YCBCR_422_APPLE, type, NULL);
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK_TEXELS(target, 0, 0, WIDTH, HEIGHT, 0);
	glTexSubImage2D(target, 0, 0, 0, WIDTH, 2, GL_YCBCR_422_APPLE, type, (const void *) (sizeof(image[0]) * 2));
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK_TEXELS(target, 0, 0, WIDTH, 2, 2);
	{
		GLint bound = 0;
		glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &bound);
		CHECK((GLuint) bound == buffer);
	}
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
	glDeleteBuffers(1, &buffer);

	/* the bytes of a '2vuy' image: Cb, Y'0, Cr, Y'1 */
	{
		unsigned char bytes[HEIGHT][WIDTH * 2];
#ifdef __BIG_ENDIAN__
		GLenum vuy = GL_UNSIGNED_SHORT_8_8_REV_APPLE;
#else
		GLenum vuy = GL_UNSIGNED_SHORT_8_8_APPLE;
#endif
		for (y = 0; y < HEIGHT; y++) {
			for (x = 0; x < WIDTH; x++) {
				bytes[y][x * 2] = (unsigned char) (x % 2 ? colours[y].cr : colours[y].cb);
				bytes[y][x * 2 + 1] = (unsigned char) colours[y].y;
			}
		}
		glTexImage2D(target, 0, GL_RGB, WIDTH, HEIGHT, 0, GL_YCBCR_422_APPLE, vuy, bytes);
		CHECK(glGetError() == GL_NO_ERROR);
		CHECK_TEXELS(target, 0, 0, WIDTH, HEIGHT, 0);
	}

	/* a negative size is still an error */
	glTexSubImage2D(target, 0, 0, 0, -1, 1, GL_YCBCR_422_APPLE, type, image);
	CHECK(glGetError() == GL_INVALID_VALUE);

	glDeleteTextures(1, &texture);
}

int main(void)
{
	CGLPixelFormatAttribute attributes[] = { (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj format = NULL;
	CGLContextObj context = NULL;
	GLint count = 0;

	if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || !format
		|| CGLCreateContext(format, NULL, &context) != kCGLNoError || CGLSetCurrentContext(context) != kCGLNoError) {
		printf("FAIL: no OpenGL context\n");
		return 1;
	}
	printf("renderer: %s\n", (const char *) glGetString(GL_RENDERER));
	CHECK(strstr((const char *) glGetString(GL_EXTENSIONS), "GL_APPLE_ycbcr_422") != NULL);

	run(GL_TEXTURE_2D, GL_UNSIGNED_SHORT_8_8_APPLE);
	run(GL_TEXTURE_2D, GL_UNSIGNED_SHORT_8_8_REV_APPLE);
	run(GL_TEXTURE_RECTANGLE_ARB, GL_UNSIGNED_SHORT_8_8_APPLE);
	run(GL_TEXTURE_RECTANGLE_ARB, GL_UNSIGNED_SHORT_8_8_REV_APPLE);

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	CGLDestroyPixelFormat(format);
	printf(g_failures ? "FAILED (%d)\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
