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
 * rectangle textures. Known colours are uploaded and read back as BGRA. The other commands that take the format are
 * tested with the values and errors that macOS 10.14.4, 26.7.3 and 27.3 give (black-box observation), within 2.
 */

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opengl_apple_422_surface.h"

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

/* Two pairs, and what macOS makes of them */
static const unsigned short pairs[4] = { 0x175a, 0x6faa, 0x6c48, 0xd4cc };
static const unsigned char pairColours[4][3] = { { 75, 0, 0 }, { 178, 91, 34 }, { 228, 67, 0 }, { 255, 188, 115 } };

static unsigned short typed(unsigned short value, GLenum type)
{
	return type == GL_UNSIGNED_SHORT_8_8_APPLE ? value : (unsigned short) (value << 8 | value >> 8);
}

static void checkPairs(const unsigned char *rgba, int first, int count, int line)
{
	for (int x = 0; x < count; x++)
		for (int i = 0; i < 3; i++)
			if (abs(rgba[4 * x + i] - pairColours[first + x][i]) > 2) {
				printf("FAIL %d: pixel %d is %d %d %d\n", line, x, rgba[4 * x], rgba[4 * x + 1], rgba[4 * x + 2]);
				g_failures++;
				return;
			}
}

static void checkWords(const unsigned short *actual, const unsigned short *expected, int count, GLenum type, int line)
{
	for (int x = 0; x < count; x++) {
		unsigned short value = typed(actual[x], type);
		if (abs((value >> 8) - (expected[x] >> 8)) > 2 || abs((value & 255) - (expected[x] & 255)) > 2) {
			printf("FAIL %d: word %d is %04x, want %04x\n", line, x, value, expected[x]);
			g_failures++;
		}
	}
}

static int hasExtension(const char *name)
{
	return strstr((const char *) glGetString(GL_EXTENSIONS), name) != NULL;
}

static void images1D3D(GLenum type)
{
	unsigned short words[4], volume[2][3][2];
	unsigned char rgba[2 * 2 * 2 * 4];
	GLuint texture[2];
	for (int i = 0; i < 4; i++)
		words[i] = typed(pairs[i], type);
	glGenTextures(2, texture);
	glBindTexture(GL_TEXTURE_1D, texture[0]);
	glTexImage1D(GL_TEXTURE_1D, 0, GL_RGB, 4, 0, GL_YCBCR_422_APPLE, type, words);
	CHECK(glGetError() == GL_NO_ERROR);
	glGetTexImage(GL_TEXTURE_1D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 0, 4, __LINE__);
	glTexSubImage1D(GL_TEXTURE_1D, 0, 0, 2, GL_YCBCR_422_APPLE, type, words + 2);
	glGetTexImage(GL_TEXTURE_1D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 2, 2, __LINE__);
	checkPairs(rgba + 8, 2, 2, __LINE__);

	/* images of two rows, three rows apart; the second one has the pairs the other way round */
	memset(volume, 0, sizeof(volume));
	memcpy(volume[0], words, 8);
	memcpy(volume[1][0], words + 2, 4);
	memcpy(volume[1][1], words, 4);
	glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 3);
	glBindTexture(GL_TEXTURE_3D, texture[1]);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB, 2, 2, 2, 0, GL_YCBCR_422_APPLE, type, volume);
	CHECK(glGetError() == GL_NO_ERROR);
	glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 0, 4, __LINE__);
	checkPairs(rgba + 16, 2, 2, __LINE__);
	checkPairs(rgba + 24, 0, 2, __LINE__);
	glPixelStorei(GL_UNPACK_SKIP_IMAGES, 1);
	glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, 2, 2, 1, GL_YCBCR_422_APPLE, type, volume);
	glPixelStorei(GL_UNPACK_SKIP_IMAGES, 0);
	glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 0);
	CHECK(glGetError() == GL_NO_ERROR);
	glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 2, 2, __LINE__);
	checkPairs(rgba + 8, 0, 2, __LINE__);

#ifndef __ppc__ /* the extensions' names for the same functions */
	glTexImage3DEXT(GL_TEXTURE_3D, 0, GL_RGB, 2, 2, 1, 0, GL_YCBCR_422_APPLE, type, words);
	CHECK(glGetError() == GL_NO_ERROR);
	glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 0, 4, __LINE__);
	glTexSubImage3DEXT(GL_TEXTURE_3D, 0, 0, 0, 0, 2, 1, 1, GL_YCBCR_422_APPLE, type, words + 2);
	glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 2, 2, __LINE__);
	CHECK(glGetError() == GL_NO_ERROR);
#endif
	glDeleteTextures(2, texture);
}

/* Readbacks: full range luma and chroma, the chroma of a pair being the mean. */
static void readbacks(GLenum type)
{
	static const unsigned char source[4][4] = {
		{ 255, 0, 0, 255 }, { 0, 255, 0, 255 }, { 0, 0, 255, 255 }, { 255, 255, 255, 255 }
	};
	static const unsigned short expected[4] = { 0x4c3f, 0x9589, 0x1dbf, 0xff75 };
	unsigned short out[2][8];
	unsigned char rgba[4][4];
	GLuint texture, framebuffer, buffer;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, source);

	memset(out, 0x7d, sizeof(out));
	glGetTexImage(GL_TEXTURE_2D, 0, GL_YCBCR_422_APPLE, type, out[0] + 1);
	CHECK(glGetError() == GL_NO_ERROR);
	checkWords(out[0] + 1, expected, 4, type, __LINE__);
	CHECK(out[0][0] == 0x7d7d && out[0][5] == 0x7d7d);

	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);
	CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);

	/* into a buffer object, at the second pixel of the second row */
	memset(out, 0x7d, sizeof(out));
	glGenBuffers(1, &buffer);
	glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
	glBufferData(GL_PIXEL_PACK_BUFFER, sizeof(out), out, GL_STREAM_READ);
	glPixelStorei(GL_PACK_ROW_LENGTH, 8);
	glPixelStorei(GL_PACK_SKIP_ROWS, 1);
	glPixelStorei(GL_PACK_SKIP_PIXELS, 1);
	glReadPixels(0, 0, 4, 1, GL_YCBCR_422_APPLE, type, NULL);
	CHECK(glGetError() == GL_NO_ERROR);
	memset(out, 0, sizeof(out));
	glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, sizeof(out), out);
	checkWords(out[1] + 1, expected, 4, type, __LINE__);
	CHECK(out[0][7] == 0x7d7d && out[1][0] == 0x7d7d && out[1][5] == 0x7d7d);
	/* too long for the object, at an odd offset, and with the object mapped */
	glReadPixels(0, 0, 4, 1, GL_YCBCR_422_APPLE, type, (void *) 16);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glReadPixels(0, 0, 4, 1, GL_YCBCR_422_APPLE, type, (void *) 1);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	CHECK(glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_WRITE) != NULL);
	glReadPixels(0, 0, 4, 1, GL_YCBCR_422_APPLE, type, NULL);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
	glPixelStorei(GL_PACK_ROW_LENGTH, 0);
	glPixelStorei(GL_PACK_SKIP_ROWS, 0);
	glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
	glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
	glDeleteBuffers(1, &buffer);

	/* an error of the host's is raised once, after one that was already there, and nothing is written */
	memset(out, 0x7d, sizeof(out));
	glEnable(0xffff);
	glReadPixels(0, 0, -1, 1, GL_YCBCR_422_APPLE, type, out);
	CHECK(glGetError() == GL_INVALID_ENUM);
	while (glGetError() != GL_NO_ERROR)
		;
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, 0, 0);
	glReadPixels(0, 0, 4, 1, GL_YCBCR_422_APPLE, type, out);
	CHECK(glGetError() == GL_INVALID_FRAMEBUFFER_OPERATION_EXT);
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK(out[0][0] == 0x7d7d);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);

	/* glDrawPixels, directly and from a display list */
	unsigned short words[4];
	for (int i = 0; i < 4; i++)
		words[i] = typed(pairs[i], type);
	glViewport(0, 0, 4, 1);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glRasterPos2f(-1, -1);
	glDrawPixels(4, 1, GL_YCBCR_422_APPLE, type, words);
	glReadPixels(0, 0, 4, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	CHECK(glGetError() == GL_NO_ERROR);
	checkPairs(rgba[0], 0, 4, __LINE__);
	GLuint list = glGenLists(1);
	glNewList(list, GL_COMPILE);
	glDrawPixels(2, 1, GL_YCBCR_422_APPLE, type, words + 2);
	glEndList();
	glCallList(list);
	glReadPixels(0, 0, 4, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	CHECK(glGetError() == GL_NO_ERROR);
	checkPairs(rgba[0], 2, 2, __LINE__);
	glDeleteLists(list, 1);

	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glDeleteFramebuffersEXT(1, &framebuffer);
	glDeleteTextures(1, &texture);
}

static void errors(GLenum type)
{
	unsigned short words[9] = { 0 };
	unsigned char rgba[16];
	GLuint texture, buffer;
	for (int i = 0; i < 4; i++)
		words[1 + i] = typed(pairs[i], type);
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	/* the pair begins with the first pixel that is used, also after an odd number of skipped ones */
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 4, 1, 0, GL_YCBCR_422_APPLE, type, words);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
	CHECK(glGetError() == GL_NO_ERROR);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 0, 4, __LINE__);

	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, 1, GL_YCBCR_422_APPLE, GL_UNSIGNED_BYTE, words);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 2, 1, GL_RGBA, type, words);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, 1, GL_YCBCR_422_APPLE, 0x1234, words);
	CHECK(glGetError() == GL_INVALID_ENUM);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, type, rgba);
	CHECK(glGetError() == GL_INVALID_OPERATION);

	glGenBuffers(1, &buffer);
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
	glBufferData(GL_PIXEL_UNPACK_BUFFER, 8, words, GL_STREAM_DRAW);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, 1, GL_YCBCR_422_APPLE, type, (void *) 2);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 2, 1, GL_YCBCR_422_APPLE, type, (void *) 1);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	CHECK(glMapBuffer(GL_PIXEL_UNPACK_BUFFER, GL_READ_ONLY) != NULL);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 2, 1, GL_YCBCR_422_APPLE, type, NULL);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
	glDeleteBuffers(1, &buffer);
	CHECK(glGetError() == GL_NO_ERROR);

	/* none of these changed it */
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 0, 4, __LINE__);

	/* a proxy has no image to convert */
	glTexImage2D(GL_PROXY_TEXTURE_2D, 0, GL_RGB8, 4096, 4096, 0, GL_YCBCR_422_APPLE, type, words);
	CHECK(glGetError() == GL_NO_ERROR);
	GLint width = 0;
	glGetTexLevelParameteriv(GL_PROXY_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
	CHECK(width == 4096);
	glDeleteTextures(1, &texture);
}

static void imaging(GLenum type)
{
	static const unsigned short grey[2] = { 0xff80, 0x0080 };
	unsigned short words[4], out[2];
	unsigned char rgba[4][4];
	if (!hasExtension("GL_ARB_imaging")) {
		printf("no GL_ARB_imaging\n");
		return;
	}
	for (int i = 0; i < 4; i++)
		words[i] = typed(pairs[i], type);
	glColorTable(GL_COLOR_TABLE, GL_RGB8, 4, GL_YCBCR_422_APPLE, type, words);
	glGetColorTable(GL_COLOR_TABLE, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	CHECK(glGetError() == GL_NO_ERROR);
	checkPairs(rgba[0], 0, 4, __LINE__);
	glColorSubTable(GL_COLOR_TABLE, 0, 2, GL_YCBCR_422_APPLE, type, words + 2);
	glGetColorTable(GL_COLOR_TABLE, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	CHECK(glGetError() == GL_NO_ERROR);
	checkPairs(rgba[0], 2, 2, __LINE__);

	memset(rgba, 0, sizeof(rgba));
	memset(rgba[0], 255, 4);
	glColorTable(GL_COLOR_TABLE, GL_RGB8, 2, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	glGetColorTable(GL_COLOR_TABLE, GL_YCBCR_422_APPLE, type, out);
	CHECK(glGetError() == GL_NO_ERROR);
	checkWords(out, grey, 2, type, __LINE__);

	glConvolutionFilter1D(GL_CONVOLUTION_1D, GL_RGB8, 2, GL_YCBCR_422_APPLE, type, words);
	glGetConvolutionFilter(GL_CONVOLUTION_1D, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba[0], 0, 2, __LINE__);
	glConvolutionFilter2D(GL_CONVOLUTION_2D, GL_RGB8, 2, 2, GL_YCBCR_422_APPLE, type, words);
	glGetConvolutionFilter(GL_CONVOLUTION_2D, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba[0], 0, 4, __LINE__);
	CHECK(glGetError() == GL_NO_ERROR);
	unsigned char column[4][4];
	glSeparableFilter2D(GL_SEPARABLE_2D, GL_RGB8, 2, 2, GL_YCBCR_422_APPLE, type, words, words + 2);
	glGetSeparableFilter(GL_SEPARABLE_2D, GL_RGBA, GL_UNSIGNED_BYTE, rgba, column, NULL);
	CHECK(glGetError() == GL_NO_ERROR);
	checkPairs(rgba[0], 0, 2, __LINE__);
	checkPairs(column[0], 2, 2, __LINE__);
}

static void coreContext(void)
{
#ifndef __ppc__ /* core contexts do not have the format */
	CGLPixelFormatAttribute attributes[] = {
		kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute) kCGLOGLPVersion_3_2_Core, (CGLPixelFormatAttribute) 0
	};
	CGLPixelFormatObj format = NULL;
	CGLContextObj context = NULL;
	GLint count = 0;
	GLuint texture;
	CHECK(CGLChoosePixelFormat(attributes, &format, &count) == kCGLNoError && format != NULL);
	CHECK(CGLCreateContext(format, NULL, &context) == kCGLNoError && CGLSetCurrentContext(context) == kCGLNoError);
	CGLReleasePixelFormat(format);
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 4, 1, 0, GL_YCBCR_422_APPLE, GL_UNSIGNED_SHORT_8_8_APPLE, pairs);
	CHECK(glGetError() == GL_INVALID_ENUM);
	IOSurfaceRef surface = make422Surface(pairs);
	CHECK(surface != NULL && CGLTexImageIOSurface2D(context, GL_TEXTURE_RECTANGLE, GL_RGB8, 4, 1, GL_YCBCR_422_APPLE,
		GL_UNSIGNED_SHORT_8_8_APPLE, surface, 0) == kCGLBadValue);
	if (surface)
		CFRelease(surface);
	CGLSetCurrentContext(NULL);
	CGLReleaseContext(context);
#endif
}

static void surfaces(CGLContextObj context, GLenum type)
{
#ifndef __ppc__
	static const unsigned short red[4] = { 0x515a, 0x51f0, 0x515a, 0x51f0 };
	unsigned short words[4];
	unsigned char rgba[16];
	GLuint texture;
	for (int i = 0; i < 4; i++)
		words[i] = typed(pairs[i], type);
	IOSurfaceRef surface = make422Surface(words);
	CHECK(surface != NULL);
	if (!surface)
		return;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_RECTANGLE_ARB, texture);
	CHECK(CGLTexImageIOSurface2D(context, GL_TEXTURE_RECTANGLE_ARB, GL_RGBA8, 4, 1, GL_YCBCR_422_APPLE, type, surface, 0)
		== kCGLBadValue);
	CHECK(CGLTexImageIOSurface2D(context, GL_TEXTURE_RECTANGLE_ARB, GL_RGB8, 4, 1, GL_YCBCR_422_APPLE, type, surface, 0)
		== kCGLNoError);
	glGetTexImage(GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	CHECK(glGetError() == GL_NO_ERROR);
	checkPairs(rgba, 0, 4, __LINE__);
	/* what is drawn into it has the range that uploads take */
	GLuint framebuffer;
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_RECTANGLE_ARB, texture, 0);
	if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT) {
		glClearColor(1, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glFlush();
		CHECK(IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
		checkWords(IOSurfaceGetBaseAddress(surface), red, 4, type, __LINE__);
		IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
	}
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glDeleteFramebuffersEXT(1, &framebuffer);
	glDeleteTextures(1, &texture);
	CFRelease(surface);
	CHECK(glGetError() == GL_NO_ERROR);
#endif
}

#include <OpenGL/CGLMacro.h>

/* The same functions through the context's dispatch table */
static void macros(CGLContextObj cgl_ctx, GLenum type)
{
	unsigned short words[4], out[4] = { 0 };
	static const unsigned char white[4][4] = {
		{ 255, 255, 255, 255 }, { 255, 255, 255, 255 }, { 0, 0, 0, 255 }, { 0, 0, 0, 255 }
	};
	static const unsigned short expected[4] = { 0xff80, 0xff80, 0x0080, 0x0080 };
	unsigned char rgba[16];
	GLuint texture;
	for (int i = 0; i < 4; i++)
		words[i] = typed(pairs[i], type);
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_RECTANGLE_ARB, texture);
	glTexImage2D(GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGB, 4, 1, 0, GL_YCBCR_422_APPLE, type, words);
	CHECK(glGetError() == GL_NO_ERROR);
	glGetTexImage(GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	checkPairs(rgba, 0, 4, __LINE__);
	glTexSubImage2D(GL_TEXTURE_RECTANGLE_ARB, 0, 0, 0, 4, 1, GL_RGBA, GL_UNSIGNED_BYTE, white);
	glGetTexImage(GL_TEXTURE_RECTANGLE_ARB, 0, GL_YCBCR_422_APPLE, type, out);
	CHECK(glGetError() == GL_NO_ERROR);
	checkWords(out, expected, 4, type, __LINE__);
	glDeleteTextures(1, &texture);
}

#undef glGetString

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
	for (int i = 0; i < 2; i++) {
		GLenum type = i ? GL_UNSIGNED_SHORT_8_8_REV_APPLE : GL_UNSIGNED_SHORT_8_8_APPLE;
		images1D3D(type);
		readbacks(type);
		errors(type);
		imaging(type);
		surfaces(context, type);
		macros(context, type);
	}

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	CGLDestroyPixelFormat(format);
	coreContext();
	printf(g_failures ? "FAILED (%d)\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
