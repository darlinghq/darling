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

// The Unicode Bidirectional Algorithm (UAX #9) for text layout, done by ICU.

#include "NSBidiHelper.h"
#include <unicode/ubidi.h>
#include <unicode/uchar.h>
#include <unicode/utf16.h>
#include <stdlib.h>
#include <string.h>

BOOL NSBidiHelperNeedsBidi(const unichar *text, NSUInteger length) {
    for (NSUInteger i = 0; i < length; i++) {
        unichar c = text[i];
        if (c < 0x0590)
            continue;
        // Right-to-left letters and digits (U+D802, U+D803, U+D83A and U+D83B
        // lead the right-to-left blocks beyond the BMP) and the marks,
        // embeddings, overrides and isolates that set that direction.
        if (c <= 0x08FF || c == 0x200F || c == 0x202B || c == 0x202E || c == 0x2067 ||
            (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFE) ||
            c == 0xD802 || c == 0xD803 || c == 0xD83A || c == 0xD83B)
            return YES;
    }
    return NO;
}

uint8_t NSBidiHelperBaseLevel(const unichar *text, NSUInteger length, NSWritingDirection direction) {
    if (direction == NSWritingDirectionRightToLeft)
        return 1;
    if (direction == NSWritingDirectionLeftToRight)
        return 0;
    return ubidi_getBaseDirection((const UChar *) text, (int32_t) length) == UBIDI_RTL ? 1 : 0;
}

void NSBidiHelperParagraph(uint8_t baseLevel, const unichar *text, uint8_t *levels, NSUInteger length) {
    UErrorCode status = U_ZERO_ERROR;
    UBiDi *bidi = ubidi_open();
    memset(levels, baseLevel, length);
    ubidi_setPara(bidi, (const UChar *) text, (int32_t) length, baseLevel, NULL, &status);
    const UBiDiLevel *resolved = ubidi_getLevels(bidi, &status);
    if (U_SUCCESS(status) && resolved != NULL)
        memcpy(levels, resolved, length);
    ubidi_close(bidi);
}

// Rule L1: separators, and the whitespace before them and at the end of a line,
// take the paragraph level.
static void resetWhitespaceLevels(uint8_t baseLevel, const unichar *text, uint8_t *levels, NSUInteger length) {
    BOOL trailing = YES;
    for (NSUInteger i = length; i-- > 0;) {
        switch (u_charDirection(text[i])) {
        case U_BLOCK_SEPARATOR:
        case U_SEGMENT_SEPARATOR:
            levels[i] = baseLevel;
            trailing = YES;
            break;
        case U_WHITE_SPACE_NEUTRAL:
        case U_BOUNDARY_NEUTRAL:
        case U_LEFT_TO_RIGHT_EMBEDDING:
        case U_LEFT_TO_RIGHT_OVERRIDE:
        case U_RIGHT_TO_LEFT_EMBEDDING:
        case U_RIGHT_TO_LEFT_OVERRIDE:
        case U_POP_DIRECTIONAL_FORMAT:
        case U_FIRST_STRONG_ISOLATE:
        case U_LEFT_TO_RIGHT_ISOLATE:
        case U_RIGHT_TO_LEFT_ISOLATE:
        case U_POP_DIRECTIONAL_ISOLATE:
            if (trailing)
                levels[i] = baseLevel;
            break;
        default:
            trailing = NO;
        }
    }
}

// Whether the code unit is drawn together with the one before it.
static BOOL continuesCharacter(unichar c) {
    int8_t type = u_charType(c);
    return U16_IS_TRAIL(c) || type == U_NON_SPACING_MARK || type == U_ENCLOSING_MARK;
}

// Rule L2, then L3: in a right-to-left run a character stays in front of its
// marks, as glyphs without positioning are drawn.
static void reorderItems(NSUInteger *items, const unichar *text, const uint8_t *levels, NSUInteger length) {
    int32_t *order = malloc(length * sizeof(*order));
    NSUInteger *logical = malloc(length * sizeof(*logical));
    if (order != NULL && logical != NULL) {
        memcpy(logical, items, length * sizeof(*logical));
        ubidi_reorderVisual(levels, (int32_t) length, order);
        for (NSUInteger i = 0; text != NULL && i < length; i++) {
            NSUInteger end = i;
            while (end + 1 < length && (levels[order[end]] & 1) && order[end] > 0 &&
                   continuesCharacter(text[order[end]]) && order[end + 1] == order[end] - 1)
                end++;
            for (NSUInteger a = i, b = end; a < b; a++, b--) {
                int32_t swapped = order[a];
                order[a] = order[b];
                order[b] = swapped;
            }
            i = end;
        }
        for (NSUInteger i = 0; i < length; i++)
            items[i] = logical[order[i]];
    }
    free(order);
    free(logical);
}

void NSBidiHelperResolveLine(uint8_t baseLevel, const unichar *text, uint8_t *levels, NSUInteger length) {
    resetWhitespaceLevels(baseLevel, text, levels, length);
}

void NSBidiHelperReorder(NSUInteger *items, const unichar *text, const uint8_t *levels, NSUInteger length) {
    reorderItems(items, text, levels, length);
}

void NSBidiHelperMirror(unichar *text, const uint8_t *levels, NSUInteger length) {
    for (NSUInteger i = 0; i < length; i++) {
        if (levels[i] & 1) {
            UChar32 mirrored = u_charMirror(text[i]);
            if (mirrored <= 0xFFFF)
                text[i] = (unichar) mirrored;
        }
    }
}
