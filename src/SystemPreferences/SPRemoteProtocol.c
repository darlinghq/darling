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

#include <string.h>

SPRReader SPRRead(const void *bytes, size_t length)
{
    SPRReader r = { bytes, length, bytes != NULL || length == 0 };
    return r;
}

const uint8_t *SPRReadBytes(SPRReader *r, size_t length)
{
    if (!r->ok || length > r->left) {
        r->ok = false;
        return NULL;
    }
    const uint8_t *bytes = r->bytes;
    if (length != 0)
        r->bytes += length;
    r->left -= length;
    return bytes;
}

uint32_t SPRReadWord(SPRReader *r)
{
    const uint8_t *p = SPRReadBytes(r, 4);
    if (p == NULL)
        return 0;
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

double SPRReadPoint(SPRReader *r)
{
    uint32_t word = SPRReadWord(r);
    return (word <= INT32_MAX ? (double)word : (double)word - 4294967296.0) / 256.0;
}

static bool ValidUTF8(const uint8_t *p, size_t length)
{
    while (length != 0) {
        unsigned lead = *p++;
        --length;
        if (lead < 0x80)
            continue;
        unsigned tail;
        if (lead >= 0xc2 && lead <= 0xdf)
            tail = 1;
        else if (lead >= 0xe0 && lead <= 0xef)
            tail = 2;
        else if (lead >= 0xf0 && lead <= 0xf4)
            tail = 3;
        else
            return false;
        if (length < tail)
            return false;
        if ((lead == 0xe0 && p[0] < 0xa0) || (lead == 0xed && p[0] >= 0xa0) ||
            (lead == 0xf0 && p[0] < 0x90) || (lead == 0xf4 && p[0] >= 0x90))
            return false;
        length -= tail;
        while (tail-- != 0)
            if ((*p++ & 0xc0) != 0x80)
                return false;
    }
    return true;
}

const uint8_t *SPRReadText(SPRReader *r, uint32_t *length)
{
    *length = SPRReadWord(r);
    if (*length > SPRMaxText) {
        r->ok = false;
        return NULL;
    }
    const uint8_t *p = SPRReadBytes(r, *length);
    if (r->ok && !ValidUTF8(p, *length))
        r->ok = false;
    return r->ok ? p : NULL;
}

SPRWriter SPRWrite(void *bytes, size_t capacity)
{
    SPRWriter w = { bytes, capacity, bytes != NULL || capacity == 0 };
    return w;
}

void SPRWriteBytes(SPRWriter *w, const void *bytes, size_t length)
{
    if (!w->ok || length > w->left || (bytes == NULL && length != 0)) {
        w->ok = false;
        return;
    }
    if (length != 0) {
        memcpy(w->bytes, bytes, length);
        w->bytes += length;
    }
    w->left -= length;
}

void SPRWriteWord(SPRWriter *w, uint32_t value)
{
    const uint8_t bytes[4] = { value >> 24, value >> 16, value >> 8, value };
    SPRWriteBytes(w, bytes, sizeof(bytes));
}

void SPRWritePoint(SPRWriter *w, double value)
{
    if (!(value >= INT32_MIN / 256.0 && value <= INT32_MAX / 256.0)) {
        w->ok = false;
        return;
    }
    SPRWriteWord(w, (uint32_t)(int32_t)(value * 256.0));
}

void SPRWriteText(SPRWriter *w, const void *bytes, size_t length)
{
    if (length > SPRMaxText || (length != 0 && bytes == NULL) || !ValidUTF8(bytes, length)) {
        w->ok = false;
        return;
    }
    SPRWriteWord(w, (uint32_t)length);
    SPRWriteBytes(w, bytes, length);
}

static bool TypeInDirection(uint32_t type, SPRDirection direction)
{
    switch (type) {
    case SPROpen: case SPRSelect: case SPRShouldLeave: case SPRLeave:
    case SPRAnchor: case SPRFitHeight: case SPRFrameTaken: case SPRViewport:
    case SPRPointer: case SPRScroll: case SPRKey: case SPRFocus: case SPREdit:
    case SPRText: case SPRMenuChoice: case SPRMenuHighlight: case SPRCloseWindow: case SPRWindowTaken:
        return direction == SPRFromHost;
    case SPRLoaded: case SPRLoadFailed: case SPRLeaveAnswer: case SPRLeft:
    case SPRPaneSize: case SPRSwitchPane: case SPRHelpItems: case SPRFrame:
    case SPRTabOut: case SPREditState: case SPRTextState: case SPRCursor:
    case SPRTooltip: case SPRMenu: case SPRCancelMenu: case SPRWindow:
    case SPRRaiseWindow: case SPRWindowGone:
        return direction == SPRFromHelper;
    default:
        return false;
    }
}

bool SPRReadHeader(const void *bytes, size_t length, SPRDirection direction, SPRHeader *header)
{
    if (length < SPRHeaderSize)
        return false;
    SPRReader r = SPRRead(bytes, SPRHeaderSize);
    if (SPRReadWord(&r) != SPRMagic || SPRReadWord(&r) != SPRVersion)
        return false;
    uint32_t payload = SPRReadWord(&r);
    uint32_t type = SPRReadWord(&r);
    uint32_t sequence = SPRReadWord(&r);
    if (!r.ok || payload > SPRMaxPayload || !TypeInDirection(type, direction) || sequence == 0)
        return false;
    header->length = payload;
    header->type = type;
    header->sequence = sequence;
    return true;
}

static uint32_t BoundedWord(SPRReader *r, uint32_t maximum)
{
    uint32_t n = SPRReadWord(r);
    if (n > maximum)
        r->ok = false;
    return r->ok ? n : 0;
}

static uint32_t NonzeroWord(SPRReader *r, uint32_t maximum)
{
    uint32_t n = BoundedWord(r, maximum);
    if (n == 0)
        r->ok = false;
    return n;
}

static void Text(SPRReader *r)
{
    uint32_t n;
    SPRReadText(r, &n);
}

static void Rect(SPRReader *r)
{
    SPRReadPoint(r);
    SPRReadPoint(r);
    BoundedWord(r, SPRMaxDimension * 256);
    BoundedWord(r, SPRMaxDimension * 256);
}

static void Size(SPRReader *r)
{
    NonzeroWord(r, SPRMaxDimension * 256);
    NonzeroWord(r, SPRMaxDimension * 256);
}

static void Range(SPRReader *r)
{
    uint32_t start = SPRReadWord(r);
    uint32_t length = SPRReadWord(r);
    if (length > UINT32_MAX - start)
        r->ok = false;
}

static void Modifiers(SPRReader *r)
{
    if ((SPRReadWord(r) & ~UINT32_C(0x00ff0000)) != 0)
        r->ok = false;
}

static bool Image(SPRReader *r)
{
    uint32_t width = BoundedWord(r, SPRMaxImageDimension);
    uint32_t height = BoundedWord(r, SPRMaxImageDimension);
    if ((width == 0) != (height == 0))
        r->ok = false;
    SPRReadBytes(r, width * height * 4);
    return width != 0;
}

static void Frame(SPRReader *r)
{
    uint32_t width = NonzeroWord(r, SPRMaxDimension);
    uint32_t height = NonzeroWord(r, SPRMaxDimension);
    uint32_t x = BoundedWord(r, width);
    uint32_t y = BoundedWord(r, height);
    uint32_t w = NonzeroWord(r, width - x);
    uint32_t h = NonzeroWord(r, height - y);
    BoundedWord(r, 1);
    uint32_t capacity = NonzeroWord(r, SPRMaxSharedBytes);
    if (width * height * 4 > SPRMaxSharedBytes || w * h * 4 > capacity)
        r->ok = false;
}

static void Menu(SPRReader *r)
{
    Rect(r);
    uint32_t position = BoundedWord(r, SPRMaxMenuItems);
    BoundedWord(r, 256 * 256);
    uint32_t count = BoundedWord(r, SPRMaxMenuItems);
    uint32_t previous = 0, roots = 0, previousFlags = 0;
    for (uint32_t i = 0; i < count && r->ok; ++i) {
        uint32_t depth = BoundedWord(r, SPRMaxMenuDepth - 1);
        if (depth > previous + 1 || (i == 0 && depth != 0) ||
            (depth > previous && (previousFlags & (SPRMenuSeparator | SPRMenuCustomView))))
            r->ok = false;
        if (depth == 0)
            ++roots;
        previous = depth;
        uint32_t flags = BoundedWord(r, SPRMenuEnabled | SPRMenuSeparator | SPRMenuCustomView);
        if ((flags & (SPRMenuSeparator | SPRMenuCustomView)) && (flags & SPRMenuEnabled))
            r->ok = false;
        if ((flags & SPRMenuSeparator) && (flags & SPRMenuCustomView))
            r->ok = false;
        previousFlags = flags;
        BoundedWord(r, 2);
        BoundedWord(r, 15);
        Modifiers(r);
        Text(r);
        Text(r);
        Text(r);
        Image(r);
    }
    if (position > roots)
        r->ok = false;
}

static void Window(SPRReader *r, uint32_t surface)
{
    uint32_t parent = BoundedWord(r, SPRMaxSurface);
    uint32_t kind = BoundedWord(r, SPRWindowSheet);
    uint32_t style = SPRReadWord(r);
    // AppKit style bits through full-size content and the two HUD/utility bits.
    if (surface == 1 || parent == surface || ((kind == SPRWindowSheet) != (parent != 0)) ||
        (style & ~UINT32_C(0x0000f1df)) != 0)
        r->ok = false;
    Size(r);
    uint32_t minW = BoundedWord(r, SPRMaxDimension * 256);
    uint32_t minH = BoundedWord(r, SPRMaxDimension * 256);
    uint32_t maxW = NonzeroWord(r, SPRMaxDimension * 256);
    uint32_t maxH = NonzeroWord(r, SPRMaxDimension * 256);
    if (minW > maxW || minH > maxH)
        r->ok = false;
    SPRReadPoint(r);
    SPRReadPoint(r);
    BoundedWord(r, SPRWindowOpaque | SPRWindowTakesKeys);
    Text(r);
}

bool SPRValidatePayload(SPRType type, const void *bytes, size_t length)
{
    if (length > SPRMaxPayload)
        return false;
    SPRReader r = SPRRead(bytes, length);
    uint32_t surface = 0;
    switch (type) {
    case SPRFrameTaken: case SPRLoaded: case SPRLoadFailed: case SPRLeaveAnswer:
    case SPRLeft: case SPRWindowTaken: case SPRMenuChoice: case SPRMenuHighlight: case SPRCancelMenu:
        NonzeroWord(&r, UINT32_MAX);
        break;
    default:
        break;
    }
    switch (type) {
    case SPRFrame: case SPRFrameTaken: case SPRViewport: case SPRPointer: case SPRScroll:
    case SPRKey: case SPRFocus: case SPRTabOut: case SPREdit: case SPREditState:
    case SPRText: case SPRTextState: case SPRCursor: case SPRTooltip: case SPRMenu:
    case SPRWindow: case SPRRaiseWindow: case SPRWindowGone: case SPRCloseWindow: case SPRWindowTaken:
        surface = NonzeroWord(&r, SPRMaxSurface);
        break;
    default:
        break;
    }
    switch (type) {
    case SPROpen: {
        uint32_t n;
        const uint8_t *path = SPRReadText(&r, &n);
        if (path == NULL || n == 0 || path[0] != '/' || memchr(path, 0, n) != NULL)
            r.ok = false;
        break;
    }
    case SPRSelect: case SPRAnchor: case SPRSwitchPane: case SPRTooltip:
        Text(&r);
        break;
    case SPRLoaded: case SPRPaneSize:
        Size(&r);
        break;
    case SPRLeaveAnswer:
        BoundedWord(&r, 2);
        break;
    case SPRTabOut:
        BoundedWord(&r, 1);
        break;
    case SPRFitHeight:
        NonzeroWord(&r, SPRMaxDimension * 256);
        break;
    case SPRHelpItems: {
        uint32_t count = BoundedWord(&r, SPRMaxHelpItems);
        for (uint32_t i = 0; i < count && r.ok; ++i) {
            Text(&r);
            Text(&r);
        }
        break;
    }
    case SPRFrame:
        Frame(&r);
        break;
    case SPRViewport:
        Size(&r);
        NonzeroWord(&r, SPRMaxScale);
        SPRReadPoint(&r);
        SPRReadPoint(&r);
        break;
    case SPRPointer:
        BoundedWord(&r, SPROtherDrag);
        SPRReadPoint(&r);
        SPRReadPoint(&r);
        Modifiers(&r);
        SPRReadWord(&r);
        BoundedWord(&r, 31);
        BoundedWord(&r, 255);
        BoundedWord(&r, 256);
        break;
    case SPRScroll:
        SPRReadPoint(&r);
        SPRReadPoint(&r);
        Modifiers(&r);
        SPRReadWord(&r);
        for (unsigned i = 0; i < 4; ++i)
            SPRReadPoint(&r);
        BoundedWord(&r, 1);
        BoundedWord(&r, 63);
        BoundedWord(&r, 63);
        break;
    case SPRKey:
        BoundedWord(&r, SPRKeyFlags);
        Modifiers(&r);
        SPRReadWord(&r);
        BoundedWord(&r, UINT16_MAX);
        BoundedWord(&r, 1);
        Text(&r);
        Text(&r);
        break;
    case SPRFocus:
        BoundedWord(&r, 1);
        BoundedWord(&r, 1);
        BoundedWord(&r, 2);
        break;
    case SPREdit:
        BoundedWord(&r, SPREditCount - 1);
        break;
    case SPREditState:
        BoundedWord(&r, (1 << SPREditCount) - 1);
        break;
    case SPRText:
        BoundedWord(&r, SPRUnmarkText);
        Range(&r);
        Range(&r);
        Text(&r);
        break;
    case SPRTextState:
        Range(&r);
        Range(&r);
        Rect(&r);
        break;
    case SPRCursor: {
        uint32_t kind = BoundedWord(&r, SPRCursorImage);
        SPRReadPoint(&r);
        SPRReadPoint(&r);
        if (Image(&r) != (kind == SPRCursorImage))
            r.ok = false;
        break;
    }
    case SPRMenu:
        Menu(&r);
        break;
    case SPRMenuChoice: case SPRMenuHighlight: {
        uint32_t depth = BoundedWord(&r, SPRMaxMenuDepth);
        for (uint32_t i = 0; i < depth && r.ok; ++i)
            BoundedWord(&r, SPRMaxMenuItems - 1);
        break;
    }
    case SPRWindow:
        Window(&r, surface);
        break;
    case SPRRaiseWindow:
        BoundedWord(&r, 1);
        // fall through
    case SPRWindowGone: case SPRCloseWindow: case SPRWindowTaken:
        if (surface == 1)
            r.ok = false;
        break;
    case SPRLoadFailed: case SPRShouldLeave: case SPRLeave: case SPRLeft:
    case SPRFrameTaken: case SPRCancelMenu:
        break;
    default:
        return false;
    }
    return r.ok && r.left == 0;
}

bool SPRDecode(const void *bytes, size_t length, SPRDirection direction, SPRHeader *header)
{
    return SPRReadHeader(bytes, length, direction, header) && length - SPRHeaderSize == header->length &&
        SPRValidatePayload(header->type, (const uint8_t *)bytes + SPRHeaderSize, header->length);
}

bool SPREncodeHeader(void *bytes, size_t capacity, SPRDirection direction,
    SPRType type, uint32_t sequence, const void *payload, size_t length)
{
    if (capacity < SPRHeaderSize || sequence == 0 || !TypeInDirection(type, direction) ||
        !SPRValidatePayload(type, payload, length))
        return false;
    SPRWriter w = SPRWrite(bytes, capacity);
    SPRWriteWord(&w, SPRMagic);
    SPRWriteWord(&w, SPRVersion);
    SPRWriteWord(&w, (uint32_t)length);
    SPRWriteWord(&w, type);
    SPRWriteWord(&w, sequence);
    return w.ok;
}
