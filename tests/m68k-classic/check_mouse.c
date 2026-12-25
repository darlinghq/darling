/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The low-memory globals of the mouse (classic_mouse.h, GUESS LM1): they follow the mouse, and a program moves the cursor by them. */
#include "classic_mouse.h"
#include "classic_be.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(name, ok) do { checks++; if (!(ok)) { failures++; printf("FAIL: %s\n", name); } } while (0)

static uint8_t low[0x1000];

static int point_is(uint32_t at, int v, int h)
{
	return (int16_t)classic_get16(low + at) == v && (int16_t)classic_get16(low + at + 2) == h;
}

static int all_are(int v, int h)
{
	return point_is(0x828, v, h) && point_is(0x82C, v, h) && point_is(0x830, v, h);
}

static void store(uint32_t at, int v, int h)
{
	classic_put16(low + at, (uint16_t)v);
	classic_put16(low + at + 2, (uint16_t)h);
}

static int moved(int16_t *p, int v, int h)
{
	p[0] = (int16_t)v;
	p[1] = (int16_t)h;
	return classic_mouse_observe(p);
}

int main(void)
{
	struct classic_error err;
	int16_t p[2];

	CHECK("without a block nothing happens", moved(p, 1, 2) == 0 && classic_mouse_observe(NULL) == 0);
	CHECK("bind", classic_mouse_bind(low, &err) == CLASSIC_OK);
	CHECK("the cursor follows the mouse and need not be drawn", low[0x8CF] != 0 && low[0x8CE] == 0);
	CHECK("the first position", moved(p, 40, 50) == 0 && all_are(40, 50));
	CHECK("the mouse moves", moved(p, 41, -7) == 0 && all_are(41, -7));

	/* the program puts the cursor at 256, 256 */
	store(0x828, 256, 256);
	store(0x82C, 256, 256);
	CHECK("points alone do not move the cursor", classic_mouse_observe(NULL) == 0 && moved(p, 41, -7) == 0 && point_is(0x82C, 256, 256));
	low[0x8CE] = low[0x8CF];
	CHECK("CrsrNew asks for the move", classic_mouse_observe(NULL) != 0 && low[0x8CE] != 0);
	CHECK("the cursor goes to MTemp", moved(p, 41, -7) != 0 && p[0] == 256 && p[1] == 256 && all_are(256, 256) && low[0x8CE] == 0);
	CHECK("once", classic_mouse_observe(NULL) == 0 && moved(p, 256, 256) == 0);
	low[0x8CE] = 0xFF;
	CHECK("a request for the place the cursor is at moves nothing", classic_mouse_observe(NULL) != 0 && moved(p, 256, 256) == 0 && all_are(256, 256)
		&& low[0x8CE] == 0);
	CHECK("a movement from there", moved(p, 250, 260) == 0 && all_are(250, 260));

	/* the mouse moves on between the program's reading and the move */
	store(0x828, 256, 256);
	store(0x82C, 256, 256);
	store(0x830, 256, 256);
	low[0x8CE] = 0xFF;
	low[0x8CF] = 0xFF;
	CHECK("what the mouse moved since then is kept", moved(p, 252, 270) != 0 && p[0] == 258 && p[1] == 266 && all_are(258, 266));

	store(0x828, 32767, -32768);
	low[0x8CE] = 1;
	CHECK("a place off the coordinate plane is limited to it", moved(p, 300, 200) != 0 && p[0] == 32767 && p[1] == -32768);

	CHECK("bind again", classic_mouse_bind(low, &err) == CLASSIC_OK);
	store(0x828, 10, 20);
	low[0x8CE] = 1;
	CHECK("a move before any position was known", moved(p, 300, 200) != 0 && p[0] == 10 && p[1] == 20);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
