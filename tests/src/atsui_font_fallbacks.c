// CFLAGS: -framework ApplicationServices
/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// ATSUSetFontFallbacks and ATSUGetFontFallbacks: the fonts used for a character that the font of a style does not have.
// The fonts are looked up with ATSUMatchFontsToText, so the test does not depend on the names of installed fonts.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

static UniChar character;
static ATSUStyle style;
static ATSUTextLayout layout;

static void setFont(ATSUFontID font)
{
	ATSUAttributeTag tag = kATSUFontTag;
	ByteCount size = sizeof(font);
	ATSUAttributeValuePtr value = &font;
	ATSUSetAttributes(style, 1, &tag, &size, &value);
}

// noErr when the font of the style has the character, else what replaces it
static OSStatus match(ATSUFontID* font)
{
	UniCharArrayOffset offset = 0;
	UniCharCount length = 0;
	*font = 0;
	return ATSUMatchFontsToText(layout, 0, 1, font, &offset, &length);
}

static int replacedBy(ATSUFontID wanted)
{
	ATSUFontID font;
	return match(&font) == kATSUFontsMatched && font == wanted;
}

static int notReplaced(void)
{
	ATSUFontID font;
	return match(&font) == kATSUFontsNotMatched && font == 0;
}

static Fixed width(void)
{
	ATSUTextMeasurement before = 0, after = 0, ascent = 0, descent = 0;
	ATSUGetUnjustifiedBounds(layout, 0, 1, &before, &after, &ascent, &descent);
	return after - before;
}

int main(void)
{
	static const UniChar candidates[] = {0x05d0, 0x0416, 0x03a9, 0x2192, 0x65e5};
	ATSUFontID got[3] = {77, 77, 77}, base = 0, first = 0, last = 0;
	Fixed firstWidth = 0;
	ATSUFontFallbackMethod method = 9;
	ItemCount count = 9, fonts = 0;
	expect("no fallbacks at first", ATSUGetFontFallbacks(3, got, &method, &count) == noErr && count == 0 && method == kATSUDefaultFontFallbacks);

	ATSUFontCount(&fonts);
	ATSUFontID* ids = calloc(fonts, sizeof(*ids));
	ATSUGetFontIDs(ids, fonts, &fonts);
	ATSUCreateStyle(&style);
	UniCharCount length = 1;
	ATSUCreateTextLayoutWithTextPtr(&character, 0, 1, 1, 1, &length, &style, &layout);
	ATSUSetTransientFontMatching(layout, true);
	// one font without the character and two with it, in different widths
	for (size_t c = 0; c < sizeof(candidates) / sizeof(*candidates) && !(base && first != last); c++) {
		character = candidates[c];
		base = first = last = 0;
		for (ItemCount i = 0; i < fonts; i++) {
			setFont(ids[i]);
			ATSUFontID other;
			OSStatus status = match(&other);
			if (status == kATSUFontsMatched && !base)
				base = ids[i];
			if (status != noErr)
				continue;
			if (!first) {
				first = last = ids[i];
				firstWidth = width();
			} else if (first == last && width() != firstWidth)
				last = ids[i];
		}
	}
	printf("%u fonts, U+%04X, base %u, with the character %u and %u\n", (unsigned) fonts, character, (unsigned) base, (unsigned) first, (unsigned) last);
	expect("there are fonts to test with", base && first && first != last);

	ATSUFontID both[2] = {last, first}, choices[2] = {first, last};
	for (int i = 0; i < 2; i++) {
		setFont(choices[i]);
		Fixed own = width();
		setFont(base);
		expect("ATSUSetFontFallbacks", ATSUSetFontFallbacks(1, &choices[i], kATSUSequentialFallbacksPreferred) == noErr);
		expect("the fallback font is used", replacedBy(choices[i]));
		expect("the text is as wide as in that font", width() == own);
	}
	expect("two fonts", ATSUSetFontFallbacks(2, both, kATSUSequentialFallbacksPreferred) == noErr);
	expect("the first one is used", replacedBy(last));
	expect("they can be read back", ATSUGetFontFallbacks(3, got, &method, &count) == noErr && count == 2 && got[0] == last && got[1] == first
			&& got[2] == 77 && method == kATSUSequentialFallbacksPreferred);
	ATSUFontID font;
	setFont(first);
	expect("a font that has the character is kept", match(&font) == noErr);
	setFont(base);
	expect("only the fonts of the list: one has the character", ATSUSetFontFallbacks(1, &last, kATSUSequentialFallbacksExclusive) == noErr && replacedBy(last));
	expect("only the fonts of the list: none has it", ATSUSetFontFallbacks(1, &base, kATSUSequentialFallbacksExclusive) == noErr && notReplaced());
	expect("only the last-resort font", ATSUSetFontFallbacks(0, NULL, kATSULastResortOnlyFallback) == noErr && notReplaced());
	ATSUFontID unknown = 0x7ffffff0;
	expect("an unknown font", ATSUSetFontFallbacks(1, &unknown, kATSUSequentialFallbacksPreferred) == kATSUInvalidFontErr);
	expect("back to the default", ATSUSetFontFallbacks(0, NULL, kATSUDefaultFontFallbacks) == noErr
			&& ATSUGetFontFallbacks(3, got, &method, &count) == noErr && count == 0 && method == kATSUDefaultFontFallbacks);

	ATSUDisposeTextLayout(layout);
	ATSUDisposeStyle(style);
	free(ids);
	if (!failures)
		printf("PASS\n");
	return failures ? 1 : 0;
}
