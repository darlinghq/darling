/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include "SPRemoteProtocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { \
    if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); exit(1); } \
} while (0)

#define H SPRFromHost
#define P SPRFromHelper
#define PT 256

typedef struct {
    SPRType type;
    SPRDirection direction;
    size_t count;
    uint32_t words[24];
} Fixture;

#define FIX(type, dir, ...) { type, dir, sizeof((uint32_t[]){__VA_ARGS__}) / 4, {__VA_ARGS__} }
#define EMPTY(type, dir) { type, dir, 0, {0} }

static const Fixture fixtures[] = {
    FIX(SPROpen, H, 3, 0x2f702f00),
    FIX(SPRLoaded, P, 1, 200*PT, 150*PT),
    FIX(SPRLoadFailed, P, 1),
    FIX(SPRSelect, H, 0),
    EMPTY(SPRShouldLeave, H),
    FIX(SPRLeaveAnswer, P, 2, 1),
    EMPTY(SPRLeave, H),
    FIX(SPRLeft, P, 3),
    FIX(SPRAnchor, H, 4, 0xf09f9982),
    FIX(SPRPaneSize, P, 450*PT, 300*PT),
    FIX(SPRFitHeight, H, 300*PT),
    FIX(SPRSwitchPane, P, 4, 0x70616e65),
    FIX(SPRHelpItems, P, 1, 4, 0x48656c70, 0),
    FIX(SPRFrame, P, 1, 70, 80, 3, 4, 16, 20, 1, 1280),
    FIX(SPRFrameTaken, H, 7, 1),
    FIX(SPRViewport, H, 1, 450*PT, 300*PT, 2*PT, 40*PT, 50*PT),
    FIX(SPRPointer, H, 1, SPRRightDown, -3*PT, 8*PT, 0x10000, 25, 1, 2, PT),
    FIX(SPRScroll, H, 1, 5*PT, 2*PT, 0, 900, 0, PT, 0, 20*PT, 1, 2, 0),
    FIX(SPRKey, H, 1, SPRKeyDown, 0x20000, 200, 30, 0, 4, 0x63616665, 4, 0x63616665),
    FIX(SPRFocus, H, 1, 1, 1, 2),
    FIX(SPRTabOut, P, 1, 1),
    FIX(SPREdit, H, 1, SPRPaste),
    FIX(SPREditState, P, 1, (1 << SPRPaste) | (1 << SPRSelectAll)),
    FIX(SPRText, H, 1, SPRMarkText, UINT32_MAX, 0, 0, 2, 4, 0x74657874),
    FIX(SPRTextState, P, 1, 1, 2, 2, 3, 10*PT, 45*PT, PT, 12*PT),
    FIX(SPRCursor, P, 2, SPRCursorImage, 0, 0, 1, 1, 0x00ff00ff),
    FIX(SPRTooltip, P, 1, 4, 0x54697021),
    FIX(SPRMenu, P, 1, 2*PT, PT, 30*PT, 12*PT, 1, 13*PT, 1,
        0, SPRMenuEnabled, 1, 0, 0, 4, 0x4974656d, 0, 0, 1, 1, 0xffffffff),
    FIX(SPRMenuChoice, H, 9, 2, 1, 3),
    FIX(SPRMenuHighlight, H, 9, 0),
    FIX(SPRCancelMenu, P, 9),
    FIX(SPRWindow, P, 3, 2, SPRWindowSheet, 0x41, 300*PT, 100*PT,
        40*PT, 20*PT, 450*PT, 500*PT, 0, 0, 3, 4, 0x54657374),
    FIX(SPRRaiseWindow, P, 3, 1),
    FIX(SPRWindowGone, P, 3),
    FIX(SPRCloseWindow, H, 3),
    FIX(SPRWindowTaken, H, 16, 3),
};

static size_t Encode(const Fixture *fixture, uint8_t bytes[128])
{
    SPRWriter writer = SPRWrite(bytes + SPRHeaderSize, 128 - SPRHeaderSize);
    size_t length = fixture->count * 4;
    for (size_t i = 0; i < fixture->count; ++i)
        SPRWriteWord(&writer, fixture->words[i]);
    if (fixture->type == SPROpen)
        --length; // The three-byte path has no padding.
    CHECK(writer.ok);
    CHECK(SPREncodeHeader(bytes, 128, fixture->direction, fixture->type, 0x01020304,
        bytes + SPRHeaderSize, length));
    return SPRHeaderSize + length;
}

static void ByteOrder(void)
{
    static const uint8_t expected[] = {
        0x53,0x50,0x52,0x50, 0,0,0,1, 0,0,0,7, 0,0,0,1, 1,2,3,4,
        0,0,0,3, '/', 'p', '/'
    };
    uint8_t frame[128] = {0};
    SPRHeader h;
    CHECK(Encode(&fixtures[0], frame) == sizeof(expected));
    CHECK(memcmp(frame, expected, sizeof(expected)) == 0);
    CHECK(SPRDecode(expected, sizeof(expected), H, &h));
    CHECK(h.type == SPROpen && h.sequence == 0x01020304 && h.length == 7);

    const uint8_t point[] = { 0xff, 0xff, 0xfd, 0x80 };
    SPRReader r = SPRRead(point, sizeof(point));
    CHECK(SPRReadPoint(&r) == -2.5);
    SPRWriter w = SPRWrite(frame, sizeof(point));
    SPRWritePoint(&w, -2.5);
    CHECK(w.ok && w.left == 0 && memcmp(frame, point, sizeof(point)) == 0);
    SPRWritePoint(&w, -2.5);
    CHECK(!w.ok);
}

static uint32_t Random(void)
{
    static uint32_t state = 0x3f48a1e2;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int main(void)
{
    ByteOrder();
    CHECK(sizeof(fixtures) / sizeof(fixtures[0]) == SPRLastType);
    SPRHeader h;
    uint8_t originals[SPRLastType][128] = {{0}};
    size_t sizes[SPRLastType];
    for (size_t i = 0; i < SPRLastType; ++i) {
        const Fixture *fixture = &fixtures[i];
        uint8_t *frame = originals[i];
        size_t size = sizes[i] = Encode(fixture, frame);
        CHECK(fixture->type == (SPRType)(i + 1));
        CHECK(SPRDecode(frame, size, fixture->direction, &h));
        CHECK(h.type == fixture->type && h.sequence == 0x01020304 && h.length == size - SPRHeaderSize);
        CHECK(!SPRDecode(frame, size, fixture->direction == H ? P : H, &h));
        CHECK(!SPRDecode(frame, size + 1, fixture->direction, &h));
        for (size_t n = 0; n < size; ++n) {
            uint8_t *shortFrame = malloc(n ? n : 1);
            CHECK(shortFrame != NULL);
            memcpy(shortFrame, frame, n);
            CHECK(!SPRDecode(shortFrame, n, fixture->direction, &h));
            if (n >= SPRHeaderSize)
                CHECK(!SPRValidatePayload(fixture->type, shortFrame + SPRHeaderSize, n - SPRHeaderSize));
            free(shortFrame);
        }
    }

    uint8_t bad[128];
    memcpy(bad, originals[0], sizeof(bad));
    bad[8] = 0x80;
    CHECK(!SPRReadHeader(bad, sizeof(bad), H, &h));
    memcpy(bad, originals[0], sizeof(bad));
    bad[13] = 1;
    CHECK(!SPRDecode(bad, sizes[0], H, &h));
    memcpy(bad, originals[SPRKey-1], sizeof(bad));
    bad[SPRHeaderSize + 7] = 8; // Event enum.
    CHECK(!SPRDecode(bad, sizes[SPRKey-1], H, &h));
    memcpy(bad, originals[SPRFocus-1], sizeof(bad));
    bad[SPRHeaderSize + 7] = 2; // Boolean.
    CHECK(!SPRDecode(bad, sizes[SPRFocus-1], H, &h));
    memcpy(bad, originals[SPRAnchor-1], sizeof(bad));
    bad[SPRHeaderSize + 4] = 0xc0; // Overlong UTF-8.
    CHECK(!SPRDecode(bad, sizes[SPRAnchor-1], H, &h));
    memcpy(bad, originals[SPRFrame-1], sizeof(bad));
    bad[SPRHeaderSize + 23] = 100; // Damage width larger than surface.
    CHECK(!SPRDecode(bad, sizes[SPRFrame-1], P, &h));

    for (unsigned i = 0; i < 250000; ++i) {
        size_t selected = Random() % SPRLastType;
        size_t size = sizes[selected];
        memcpy(bad, originals[selected], sizeof(bad));
        unsigned changes = 1 + Random() % 6;
        for (unsigned j = 0; j < changes; ++j) {
            unsigned offset = (i & 1) && size > SPRHeaderSize ? SPRHeaderSize : 0;
            bad[offset + Random() % (size - offset)] ^= 1U << (Random() % 8);
        }
        if (SPRDecode(bad, size, fixtures[selected].direction, &h)) {
            uint8_t header[SPRHeaderSize];
            CHECK(SPREncodeHeader(header, sizeof(header), fixtures[selected].direction,
                h.type, h.sequence, bad + SPRHeaderSize, h.length));
            CHECK(memcmp(header, bad, sizeof(header)) == 0);
        }
    }
    printf("PASS protocol: %u types, every truncated prefix, 250000 mutations\n", SPRLastType);
    return 0;
}
