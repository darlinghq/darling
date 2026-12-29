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

/* DecompressImage of the Image Compression Manager with 8-bit Graphics
 * ('smc ') images, the byte order of image descriptions, and a QuickDraw
 * picture (opcode 0x8200, CompressedQuickTime) whose image is drawn through
 * the Image Compression Manager. The images are put together here, command
 * by command, after the public description of the format (MultimediaWiki,
 * "Apple SMC"). Every check reads back a pixel of a GWorld. */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

/* The eight colors of the images, none of them white. */
static const RGBColor palette[8] = {
    { 0, 0, 0 },                /* 0 black */
    { 0xFFFF, 0, 0 },           /* 1 red */
    { 0, 0xFFFF, 0 },           /* 2 green */
    { 0, 0, 0xFFFF },           /* 3 blue */
    { 0xFFFF, 0xFFFF, 0 },      /* 4 yellow */
    { 0, 0xFFFF, 0xFFFF },      /* 5 cyan */
    { 0xFFFF, 0, 0xFFFF },      /* 6 magenta */
    { 0x8080, 0x8080, 0x8080 }, /* 7 gray */
};
static const RGBColor white = { 0xFFFF, 0xFFFF, 0xFFFF };

#define DESCRIPTION_SIZE (86 + 8 + 8 * 8)

/* An image description in native byte order, with the eight colors after
 * it. */
static ImageDescriptionHandle description(OSType codec, int width,
                                          int height, size_t data_size)
{
    ImageDescriptionHandle h =
        (ImageDescriptionHandle)NewHandleClear(DESCRIPTION_SIZE);
    ImageDescription *d = *h;

    d->idSize = DESCRIPTION_SIZE;
    d->cType = codec;
    d->width = width;
    d->height = height;
    d->hRes = d->vRes = 72 << 16;
    d->dataSize = (SInt32)data_size;
    d->frameCount = 1;
    d->depth = 8;
    d->clutID = 0;
    ColorTable *t = (ColorTable *)((char *)d + 86);
    t->ctSeed = 1;
    t->ctFlags = 0;
    t->ctSize = 7;
    for (int i = 0; i < 8; i++) {
        t->ctTable[i].value = i;
        t->ctTable[i].rgb = palette[i];
    }
    return h;
}

/* The chunk header: a flag byte and the length of the chunk. */
static void header(unsigned char *data, size_t length)
{
    data[0] = 0xE1;
    data[1] = length >> 16;
    data[2] = length >> 8;
    data[3] = length;
}

/* The six bytes of an 8-color block for 16 selectors, row by row: the top
 * half's 24 bits are nibbles 0, 1, 2, 4, 5 and 6 of the bytes, the bottom
 * half's nibbles 8, 9, 10, 3, 7 and 11. */
static void octet_selectors(unsigned char *out, const unsigned char sel[16])
{
    static const int place[2][6] = { { 0, 1, 2, 4, 5, 6 },
                                     { 8, 9, 10, 3, 7, 11 } };
    unsigned char nibble[12];

    for (int half = 0; half < 2; half++) {
        uint32_t bits = 0;
        for (int i = 0; i < 8; i++)
            bits = bits << 3 | sel[half * 8 + i];
        for (int k = 0; k < 6; k++)
            nibble[place[half][k]] = bits >> (20 - 4 * k) & 0x0F;
    }
    for (int i = 0; i < 6; i++)
        out[i] = nibble[2 * i] << 4 | nibble[2 * i + 1];
}

static GWorldPtr world;

static int same(short h, short v, RGBColor want)
{
    RGBColor c;
    GetCPixel(h, v, &c);
    return (c.red >> 8) == (want.red >> 8) &&
           (c.green >> 8) == (want.green >> 8) &&
           (c.blue >> 8) == (want.blue >> 8);
}

static void clear(void)
{
    Rect all;
    GetPortBounds(world, &all);
    RGBBackColor(&white);
    EraseRect(&all);
}

static OSErr decompress(const unsigned char *data, size_t length, int width,
                        int height, const Rect *dst)
{
    ImageDescriptionHandle d = description('smc ', width, height, length);
    OSErr err = DecompressImage((Ptr)data, d, GetGWorldPixMap(world), NULL,
                                dst, srcCopy, NULL);
    DisposeHandle((Handle)d);
    return err;
}

/* 10 x 6: three blocks across, two down, the last column and row cut off. */
static void test_blocks(void)
{
    unsigned char data[128];
    size_t n = 4;
    unsigned char sel[16];

    /* block 0: sixteen colors */
    data[n++] = 0xE0;
    for (int i = 0; i < 16; i++)
        data[n++] = i % 8;
    /* block 1: a new pair (blue, yellow) */
    data[n++] = 0x80;
    data[n++] = 3;
    data[n++] = 4;
    data[n++] = 0x81;
    data[n++] = 0x18;
    /* block 2, three of its columns outside: a new quad */
    data[n++] = 0xA0;
    data[n++] = 0;
    data[n++] = 1;
    data[n++] = 2;
    data[n++] = 3;
    data[n++] = 0x1B;
    data[n++] = 0xE4;
    data[n++] = 0x00;
    data[n++] = 0xFF;
    /* block 3, the first of the second row: block 2 again, all of it */
    data[n++] = 0x20;
    /* block 4: the pair of table entry 0 */
    data[n++] = 0x90;
    data[n++] = 0;
    data[n++] = 0xF0;
    data[n++] = 0x00;
    /* block 5: a new octet, colors 0..7 */
    data[n++] = 0xC0;
    for (int i = 0; i < 8; i++)
        data[n++] = i;
    memset(sel, 0, sizeof(sel));
    sel[0] = 5; sel[1] = 6; sel[2] = 7; sel[3] = 7;
    sel[4] = 2; sel[5] = 3;
    octet_selectors(data + n, sel);
    n += 6;
    header(data, n);

    Rect dst = { 0, 0, 6, 10 };
    clear();
    CHECK(decompress(data, n, 10, 6, &dst) == noErr);
    /* block 0 */
    CHECK(same(0, 0, palette[0]) && same(3, 0, palette[3]));
    CHECK(same(0, 1, palette[4]) && same(3, 3, palette[7]));
    /* block 1 */
    CHECK(same(4, 0, palette[4]) && same(5, 0, palette[3]));
    CHECK(same(7, 1, palette[4]) && same(6, 1, palette[3]));
    CHECK(same(7, 2, palette[4]) && same(4, 3, palette[4]));
    CHECK(same(5, 3, palette[3]));
    /* block 2: only two columns show */
    CHECK(same(8, 0, palette[0]) && same(9, 0, palette[1]));
    CHECK(same(8, 1, palette[3]) && same(9, 1, palette[2]));
    CHECK(same(8, 3, palette[3]) && same(9, 2, palette[0]));
    /* block 3 has the columns of block 2 that were cut off */
    CHECK(same(0, 4, palette[0]) && same(1, 4, palette[1]));
    CHECK(same(2, 4, palette[2]) && same(3, 4, palette[3]));
    CHECK(same(2, 5, palette[1]) && same(3, 5, palette[0]));
    /* block 4 */
    CHECK(same(4, 4, palette[4]) && same(7, 4, palette[4]));
    CHECK(same(4, 5, palette[3]) && same(7, 5, palette[3]));
    /* block 5 */
    CHECK(same(8, 4, palette[5]) && same(9, 4, palette[6]));
    CHECK(same(8, 5, palette[2]) && same(9, 5, palette[3]));
    /* nothing outside the destination */
    CHECK(same(10, 0, white) && same(0, 6, white));
}

/* 24 x 4, the counts in a byte of their own: one color, the two blocks
 * before again, the block before again, and a skip. */
static size_t runs_image(unsigned char *data)
{
    size_t n = 4;

    data[n++] = 0x70; data[n++] = 0x00; data[n++] = 2;  /* block 0 green */
    data[n++] = 0x60; data[n++] = 3;                    /* block 1 blue */
    data[n++] = 0x50; data[n++] = 0x00;                 /* blocks 2, 3 */
    data[n++] = 0x30; data[n++] = 0x00;                 /* block 4 */
    data[n++] = 0x10; data[n++] = 0x00;                 /* block 5 skipped */
    header(data, n);
    return n;
}

static void test_runs(void)
{
    unsigned char data[32];
    size_t n = runs_image(data);
    Rect dst = { 0, 0, 4, 24 };

    clear();
    CHECK(decompress(data, n, 24, 4, &dst) == noErr);
    CHECK(same(0, 0, palette[2]) && same(3, 3, palette[2]));
    CHECK(same(4, 0, palette[3]) && same(7, 3, palette[3]));
    CHECK(same(8, 0, palette[2]) && same(11, 3, palette[2]));
    CHECK(same(12, 0, palette[3]) && same(15, 3, palette[3]));
    CHECK(same(16, 0, palette[3]) && same(19, 3, palette[3]));
    /* a skipped block is not drawn into: the image starts white */
    CHECK(same(20, 0, white) && same(23, 3, white));

    /* scaled to twice the size */
    SetRect(&dst, 0, 0, 48, 8);
    clear();
    CHECK(decompress(data, n, 24, 4, &dst) == noErr);
    CHECK(same(0, 0, palette[2]) && same(7, 7, palette[2]));
    CHECK(same(8, 0, palette[3]) && same(33, 1, palette[3]));
    CHECK(same(45, 6, white));
}

/* 16 x 4: a new quad and that quad from the table, then a new octet and
 * that octet from the table. */
static void test_tables(void)
{
    unsigned char data[64];
    unsigned char sel[16];
    size_t n = 4;

    data[n++] = 0xA0;
    for (int i = 4; i < 8; i++)
        data[n++] = i;
    for (int row = 0; row < 4; row++)
        data[n++] = 0x1B; /* 0 1 2 3 */
    data[n++] = 0xB0; data[n++] = 0;
    for (int row = 0; row < 4; row++)
        data[n++] = 0xE4; /* 3 2 1 0 */
    data[n++] = 0xC0;
    for (int i = 7; i >= 0; i--)
        data[n++] = i;
    for (int i = 0; i < 16; i++)
        sel[i] = i % 4;
    octet_selectors(data + n, sel);
    n += 6;
    data[n++] = 0xD0; data[n++] = 0;
    for (int i = 0; i < 16; i++)
        sel[i] = 7 - i % 8;
    octet_selectors(data + n, sel);
    n += 6;
    header(data, n);

    Rect dst = { 0, 0, 4, 16 };
    clear();
    CHECK(decompress(data, n, 16, 4, &dst) == noErr);
    CHECK(same(0, 0, palette[4]) && same(3, 2, palette[7]));
    CHECK(same(4, 1, palette[7]) && same(7, 3, palette[4]));
    CHECK(same(8, 0, palette[7]) && same(9, 0, palette[6]));
    CHECK(same(10, 3, palette[5]) && same(11, 2, palette[4]));
    CHECK(same(12, 0, palette[0]) && same(15, 0, palette[3]));
    CHECK(same(12, 1, palette[4]) && same(15, 3, palette[7]));
}

static void test_errors(void)
{
    unsigned char data[32];
    size_t n = runs_image(data);
    Rect dst = { 0, 0, 4, 24 };
    ImageDescriptionHandle d = description('smc ', 24, 4, n);

    CHECK(DecompressImage(NULL, d, GetGWorldPixMap(world), NULL, &dst,
                          srcCopy, NULL) == paramErr);
    CHECK(DecompressImage((Ptr)data, NULL, GetGWorldPixMap(world), NULL,
                          &dst, srcCopy, NULL) == paramErr);
    (*d)->cType = 'zzzz';
    clear();
    CHECK(DecompressImage((Ptr)data, d, GetGWorldPixMap(world), NULL, &dst,
                          srcCopy, NULL) == noCodecErr);
    CHECK(same(0, 0, white));
    /* Graphics is an 8-bit codec */
    (*d)->cType = 'smc ';
    (*d)->depth = 16;
    (*d)->clutID = -1;
    CHECK(DecompressImage((Ptr)data, d, GetGWorldPixMap(world), NULL, &dst,
                          srcCopy, NULL) == noCodecErr);
    DisposeHandle((Handle)d);
}

static void test_byte_order(void)
{
    ImageDescriptionHandle d = description('smc ', 24, 4, 12);
    const unsigned char *b = (const unsigned char *)*d;

    CHECK(EndianImageDescription_NtoB(d) == noErr);
    CHECK(memcmp(b + 4, "smc ", 4) == 0);
    CHECK(b[0] == 0 && b[3] == DESCRIPTION_SIZE);
    CHECK(b[32] == 0 && b[33] == 24 && b[34] == 0 && b[35] == 4);
    CHECK(b[82] == 0 && b[83] == 8 && b[84] == 0 && b[85] == 0);
    /* the color table: its size and entry 1 (red) */
    CHECK(b[86 + 6] == 0 && b[86 + 7] == 7);
    CHECK(b[94 + 8] == 0 && b[94 + 9] == 1 && b[94 + 10] == 0xFF &&
          b[94 + 11] == 0xFF && b[94 + 12] == 0);
    CHECK(EndianImageDescription_BtoN(d) == noErr);
    CHECK((*d)->cType == 'smc ' && (*d)->width == 24 && (*d)->depth == 8 &&
          (*d)->idSize == DESCRIPTION_SIZE);
    const ColorTable *t = (const ColorTable *)((const char *)*d + 86);
    CHECK(t->ctSize == 7 && t->ctTable[1].value == 1 &&
          t->ctTable[1].rgb.red == 0xFFFF && t->ctTable[7].rgb.blue == 0x8080);
    CHECK(EndianImageDescription_BtoN(NULL) == paramErr);
    DisposeHandle((Handle)d);
}

static void put16(unsigned char **p, unsigned v)
{
    *(*p)++ = v >> 8;
    *(*p)++ = v & 255;
}

static void put32(unsigned char **p, unsigned v)
{
    put16(p, v >> 16);
    put16(p, v & 0xFFFF);
}

/* A picture of frame 0,0,4,24 with one CompressedQuickTime record of the
 * 24 x 4 image of test_runs, its description big-endian as in a file. */
static void test_picture(void)
{
    unsigned char image[32], bytes[512], *p = bytes;
    const size_t n = runs_image(image);
    ImageDescriptionHandle d = description('smc ', 24, 4, n);

    EndianImageDescription_NtoB(d);
    put16(&p, 0); put16(&p, 0); put16(&p, 0); put16(&p, 4); put16(&p, 24);
    put16(&p, 0x0011); put16(&p, 0x02FF);
    put16(&p, 0x0C00);
    for (int i = 0; i < 12; i++)
        put16(&p, 0);
    put16(&p, 0x8200);
    put32(&p, 2 + 36 + 4 + 8 + 2 + 8 + 4 + 4 + DESCRIPTION_SIZE + n);
    put16(&p, 0);
    put32(&p, 0x10000); put32(&p, 0); put32(&p, 0);
    put32(&p, 0); put32(&p, 0x10000); put32(&p, 0);
    put32(&p, 0); put32(&p, 0); put32(&p, 0x40000000);
    put32(&p, 0);                               /* matte size */
    for (int i = 0; i < 4; i++)
        put16(&p, 0);                           /* matte rectangle */
    put16(&p, srcCopy);
    put16(&p, 0); put16(&p, 0); put16(&p, 4); put16(&p, 24);
    put32(&p, 0x300);                           /* accuracy */
    put32(&p, 0);                               /* no mask */
    memcpy(p, *d, DESCRIPTION_SIZE);
    p += DESCRIPTION_SIZE;
    memcpy(p, image, n);
    p += n;
    if ((p - bytes) & 1)
        *p++ = 0;
    put16(&p, 0x00FF);
    DisposeHandle((Handle)d);

    Handle picture = NewHandle(p - bytes);
    memcpy(*picture, bytes, p - bytes);
    Rect r = { 2, 2, 6, 26 };
    clear();
    DrawPicture((PicHandle)picture, &r);
    CHECK(QDError() == noErr);
    CHECK(same(2, 2, palette[2]) && same(6, 2, palette[3]));
    CHECK(same(18, 5, palette[3]) && same(22, 2, white));
    CHECK(same(1, 2, white) && same(2, 6, white));
    DisposeHandle(picture);
}

int main(void)
{
    Rect bounds = { 0, 0, 16, 64 };

    if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr || !world) {
        printf("FAIL no GWorld\n");
        return 1;
    }
    SetGWorld(world, NULL);
    test_blocks();
    test_runs();
    test_tables();
    test_errors();
    test_byte_order();
    test_picture();
    DisposeGWorld(world);
    printf("%u checks, %u failures\n", checks, failures);
    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
