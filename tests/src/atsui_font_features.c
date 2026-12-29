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

// ATSUI font features: what a font offers ('feat', ATSUI Reference "Working With Fonts") and the settings of a style
// ("Style Objects"). The values were also checked on Mac OS X 10.14.4; the quirk_ checks are what the reference does not
// say. Argument: the directory with the fonts of src/external/cocotron/tests/font-features.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void registerFont(const char* directory, const char* name)
{
	char path[2048];
	int length = snprintf(path, sizeof(path), "%s/%s.ttf", directory, name);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, length, false);
	expect(path, CTFontManagerRegisterFontsForURL(url, kCTFontManagerScopeProcess, NULL));
	CFRelease(url);
}

static ATSUFontID fontNamed(CFStringRef name)
{
	return ATSFontFindFromPostScriptName(name, kATSOptionFlagsDefault);
}

static ATSUStyle styleWith(ATSUFontID font)
{
	ATSUStyle style = NULL;
	ATSUCreateStyle(&style);
	if (font) {
		ATSUAttributeTag tag = kATSUFontTag;
		ByteCount size = sizeof(font);
		ATSUAttributeValuePtr value = &font;
		ATSUSetAttributes(style, 1, &tag, &size, &value);
	}
	return style;
}

static OSStatus set(ATSUStyle style, UInt16 type, UInt16 selector)
{
	return ATSUSetFontFeatures(style, 1, &type, &selector);
}

// Whether the style's features are exactly these, written as "type,selector type,selector"
static int has(ATSUStyle style, const char* wanted)
{
	ATSUFontFeatureType types[16];
	ATSUFontFeatureSelector selectors[16];
	ItemCount count = 99;
	char list[256] = "";
	if (ATSUGetAllFontFeatures(style, 16, types, selectors, &count) != noErr || count > 16)
		return 0;
	for (ItemCount i = 0; i < count; i++)
		snprintf(list + strlen(list), sizeof(list) - strlen(list), "%s%u,%u", i ? " " : "", types[i], selectors[i]);
	if (strcmp(list, wanted) != 0)
		printf("features are \"%s\", not \"%s\"\n", list, wanted);
	return strcmp(list, wanted) == 0;
}

static ATSUStyleComparison compare(ATSUStyle a, ATSUStyle b)
{
	ATSUStyleComparison result = 99;
	ATSUCompareStyles(a, b, &result);
	return result;
}

// The "on by default" flags of a type's selectors, as a string of 0 and 1
static const char* defaults(ATSUFontID font, UInt16 type)
{
	static char text[9];
	Boolean on[8];
	ItemCount count = 0;
	ATSUGetFontFeatureSelectors(font, type, 8, NULL, on, &count, NULL);
	for (ItemCount i = 0; i < count && i < 8; i++)
		text[i] = on[i] ? '1' : '0';
	text[count < 8 ? count : 8] = 0;
	return text;
}

static void testFont(ATSUFontID font, ATSUFontID other)
{
	ItemCount count = 0;
	ATSUFontFeatureType types[8] = {0};
	expect("ATSUCountFontFeatureTypes", ATSUCountFontFeatureTypes(font, &count) == noErr && count == 4);
	expect("ATSUCountFontFeatureTypes without a place", ATSUCountFontFeatureTypes(font, NULL) == paramErr);
	expect("ATSUGetFontFeatureTypes", ATSUGetFontFeatureTypes(font, 8, types, &count) == noErr && count == 4
			&& types[0] == 1 && types[1] == 6 && types[2] == 10 && types[3] == 35);
	types[1] = 999;
	count = 0;
	expect("a short array", ATSUGetFontFeatureTypes(font, 1, types, &count) == noErr && count == 4 && types[1] == 999);
	expect("no array, no count", ATSUGetFontFeatureTypes(font, 8, NULL, NULL) == noErr);

	ATSUFontFeatureSelector selectors[8] = {0};
	Boolean on[8], exclusive = 9;
	expect("ATSUCountFontFeatureSelectors", ATSUCountFontFeatureSelectors(font, 10, &count) == noErr && count == 3);
	expect("ATSUGetFontFeatureSelectors", ATSUGetFontFeatureSelectors(font, 10, 8, selectors, on, &count, &exclusive) == noErr
			&& count == 3 && selectors[0] == 0 && selectors[1] == 1 && selectors[2] == 2 && exclusive == 1);
	expect("a nonexclusive type", ATSUGetFontFeatureSelectors(font, 1, 8, selectors, on, &count, &exclusive) == noErr
			&& count == 2 && selectors[0] == 2 && selectors[1] == 4 && exclusive == 0);
	selectors[1] = 999;
	expect("a short selector array", ATSUGetFontFeatureSelectors(font, 1, 1, selectors, NULL, &count, NULL) == noErr
			&& count == 2 && selectors[1] == 999);
	exclusive = 9;
	count = 99;
	expect("quirk_unknown_type_and_selector: type", ATSUGetFontFeatureSelectors(font, 999, 8, selectors, on, &count, &exclusive) == noErr
			&& count == 0 && exclusive == 9);

	expect("quirk_default_selectors_from_morx: ligatures", strcmp(defaults(font, 1), "10") == 0);
	expect("quirk_default_selectors_from_morx: the default 'feat' names", strcmp(defaults(font, 6), "01") == 0);
	expect("quirk_default_selectors_from_morx: the first of an exclusive type", strcmp(defaults(font, 10), "100") == 0);
	expect("quirk_default_selectors_from_morx: none", strcmp(defaults(font, 35), "00") == 0);
	expect("quirk_default_selectors_from_morx: other flags", strcmp(defaults(other, 1), "01") == 0
			&& strcmp(defaults(other, 35), "01") == 0);
	expect("quirk_default_selectors_from_morx: over 'feat'", strcmp(defaults(other, 6), "10") == 0);

	FontNameCode code = 0;
	expect("the name code of a type", ATSUGetFontFeatureNameCode(font, 6, kATSUNoSelector, &code) == noErr && code == 259);
	expect("the name code of a selector", ATSUGetFontFeatureNameCode(font, 6, 1, &code) == noErr && code == 261);
	char name[64];
	ByteCount length = 0;
	ItemCount index = 0;
	expect("the name of the code", ATSUFindFontName(font, 261, kFontMacintoshPlatform, kFontNoScriptCode,
			kFontNoLanguageCode, sizeof(name), name, &length, &index) == noErr
			&& length == 20 && memcmp(name, "Proportional Numbers", 20) == 0);
	FontNameCode indexed = 0;
	expect("the index of the name", ATSUGetIndFontName(font, index, sizeof(name), name, &length, &indexed, NULL, NULL, NULL) == noErr
			&& indexed == 261 && length == 20);
	code = 77;
	expect("quirk_unknown_type_and_selector: selector", ATSUGetFontFeatureNameCode(font, 6, 99, &code) == kATSUNotSetErr && code == 77);
	expect("the name code of an unknown type", ATSUGetFontFeatureNameCode(font, 999, kATSUNoSelector, &code) == kATSUNotSetErr);

	ATSUFontID bad[2] = {kATSUInvalidFontID, 0x7FFFFFFF};
	for (int i = 0; i < 2; i++) {
		expect("an ID that is no font's",
				ATSUCountFontFeatureTypes(bad[i], &count) == kATSUInvalidFontErr
				&& ATSUGetFontFeatureTypes(bad[i], 0, NULL, &count) == kATSUInvalidFontErr
				&& ATSUCountFontFeatureSelectors(bad[i], 1, &count) == kATSUInvalidFontErr
				&& ATSUGetFontFeatureSelectors(bad[i], 1, 0, NULL, NULL, &count, NULL) == kATSUInvalidFontErr
				&& ATSUGetFontFeatureNameCode(bad[i], 1, 2, &code) == kATSUInvalidFontErr);
	}
}

static void testSettings(ATSUFontID font)
{
	ATSUStyle style = styleWith(font), plain = styleWith(0);
	ItemCount count = 99;
	expect("a new style has none", ATSUGetAllFontFeatures(style, 0, NULL, NULL, &count) == noErr && count == 0);
	expect("set", set(style, 10, 1) == noErr && set(style, 1, 2) == noErr && set(style, 1, 4) == noErr && has(style, "1,2 1,4 10,1"));
	expect("quirk_settings_that_replace_others: on and off", set(style, 1, 3) == noErr && has(style, "1,3 1,4 10,1"));
	expect("quirk_settings_that_replace_others: an exclusive type", set(style, 10, 2) == noErr && has(style, "1,3 1,4 10,2"));
	expect("a type the font has not", set(style, 100, 1) == noErr && set(style, 100, 2) == noErr && has(style, "1,3 1,4 10,2 100,1 100,2"));
	expect("quirk_settings_that_replace_others: without a font",
			set(plain, 10, 1) == noErr && set(plain, 10, 2) == noErr && set(plain, 6, 0) == noErr && set(plain, 6, 1) == noErr
			&& has(plain, "6,1 10,1 10,2"));

	ATSUFontFeatureType type = 999;
	ATSUFontFeatureSelector selector = 999;
	expect("ATSUGetFontFeature", ATSUGetFontFeature(style, 2, &type, &selector) == noErr && type == 10 && selector == 2);
	expect("quirk_param_errors: index", ATSUGetFontFeature(style, 5, &type, &selector) == paramErr);
	expect("quirk_param_errors: nothing to set", ATSUSetFontFeatures(style, 0, NULL, NULL) == paramErr
			&& ATSUSetFontFeatures(style, 1, NULL, NULL) == paramErr);
	expect("quirk_param_errors: no style", set(NULL, 1, 2) == paramErr && ATSUGetFontFeature(NULL, 0, &type, &selector) == paramErr
			&& ATSUGetAllFontFeatures(NULL, 0, NULL, NULL, &count) == paramErr
			&& ATSUClearFontFeatures(NULL, kATSUClearAll, NULL, NULL) == paramErr);
	ATSUFontFeatureType few[3] = {999, 999, 999};
	expect("a short array of settings", ATSUGetAllFontFeatures(style, 2, few, NULL, &count) == noErr && count == 5
			&& few[0] == 1 && few[1] == 1 && few[2] == 999);

	ATSUFontFeatureType clearType = 10;
	ATSUFontFeatureSelector clearSelector = 1;
	expect("clearing what is not set", ATSUClearFontFeatures(style, 1, &clearType, &clearSelector) == noErr
			&& has(style, "1,3 1,4 10,2 100,1 100,2"));
	clearSelector = 2;
	expect("clearing a setting", ATSUClearFontFeatures(style, 1, &clearType, &clearSelector) == noErr
			&& has(style, "1,3 1,4 100,1 100,2"));
	expect("clearing none", ATSUClearFontFeatures(style, 0, NULL, NULL) == noErr && has(style, "1,3 1,4 100,1 100,2"));
	expect("clearing all", ATSUClearFontFeatures(style, kATSUClearAll, NULL, NULL) == noErr && has(style, ""));
	ATSUDisposeStyle(style);
	ATSUDisposeStyle(plain);
}

static ATSUStyle pair(UInt16 a, UInt16 b, UInt16 c, UInt16 d)
{
	ATSUStyle style = styleWith(0);
	if (a)
		set(style, a, b);
	if (c)
		set(style, c, d);
	return style;
}

static void testCopies(ATSUFontID font)
{
	ATSUStyle source = pair(1, 2, 10, 1), empty = pair(0, 0, 0, 0), copy = NULL;
	Boolean isEmpty = 9;
	expect("a style with features is not empty", ATSUStyleIsEmpty(source, &isEmpty) == noErr && !isEmpty);
	expect("compare: more", compare(source, empty) == kATSUStyleContains && compare(empty, source) == kATSUStyleContainedBy);
	ATSUStyle same = pair(10, 1, 1, 2), other = pair(10, 2, 1, 2);
	expect("compare: equal", compare(source, same) == kATSUStyleEquals);
	expect("compare: unequal", compare(source, other) == kATSUStyleUnequal);
	expect("ATSUCreateAndCopyStyle", ATSUCreateAndCopyStyle(source, &copy) == noErr && has(copy, "1,2 10,1"));
	ItemCount attributes = 9;
	expect("ATSUClearAttributes clears all", ATSUClearAttributes(copy, kATSUClearAll, NULL) == noErr
			&& ATSUGetAllAttributes(copy, NULL, 0, &attributes) == noErr && attributes == 0);
	expect("ATSUClearAttributes keeps features", has(copy, "1,2 10,1"));
	expect("ATSUClearStyle", ATSUClearStyle(copy) == noErr && has(copy, ""));

	ATSUStyle target = pair(6, 0, 10, 2);
	expect("quirk_copies_of_features: copy", ATSUCopyAttributes(source, target) == noErr && has(target, "1,2 10,1"));
	expect("quirk_copies_of_features: copy nothing", ATSUCopyAttributes(empty, target) == noErr && has(target, ""));
	expect("quirk_copies_of_features: overwrite", ATSUOverwriteAttributes(source, target) == noErr && has(target, ""));
	expect("quirk_copies_of_features: underwrite", ATSUUnderwriteAttributes(source, target) == noErr && has(target, "1,2 10,1"));
	ATSUStyle six = pair(6, 1, 0, 0);
	expect("quirk_copies_of_features: underwrite replaces", ATSUUnderwriteAttributes(six, target) == noErr && has(target, "6,1"));
	expect("quirk_copies_of_features: underwrite nothing", ATSUUnderwriteAttributes(empty, target) == noErr && has(target, "6,1"));

	// The features that all runs of a range have
	static const UniChar text[4] = {'a', 'b', 'c', 'd'};
	ATSUStyle runs[2] = {styleWith(font), styleWith(font)}, common = pair(6, 0, 0, 0);
	set(runs[0], 1, 4);
	set(runs[0], 10, 1);
	set(runs[1], 1, 4);
	set(runs[1], 10, 2);
	UniCharCount lengths[2] = {2, 2};
	ATSUTextLayout layout = NULL;
	expect("a layout of two runs", ATSUCreateTextLayoutWithTextPtr(text, 0, 4, 4, 2, lengths, runs, &layout) == noErr);
	expect("ATSUGetContinuousAttributes", ATSUGetContinuousAttributes(layout, 0, 4, common) == noErr && has(common, "1,4"));
	ATSUDisposeTextLayout(layout);
	ATSUStyle all[] = {source, empty, copy, same, other, target, six, runs[0], runs[1], common};
	for (unsigned i = 0; i < sizeof(all) / sizeof(all[0]); i++)
		ATSUDisposeStyle(all[i]);
}

// The width of "abcde1gfi" at 100 points with one feature of the style (type 0: none). The expected widths are those
// of Mac OS X 10.14.4 with the same fonts.
static double width(ATSUFontID font, ATSUFontFeatureType type, ATSUFontFeatureSelector selector)
{
	static const UniChar text[] = {'a', 'b', 'c', 'd', 'e', '1', 'g', 'f', 'i'};
	ATSUStyle style = styleWith(font);
	Fixed size = 100 << 16;
	ATSUAttributeTag tag = kATSUSizeTag;
	ByteCount bytes = sizeof(size);
	ATSUAttributeValuePtr value = &size;
	ATSUSetAttributes(style, 1, &tag, &bytes, &value);
	if (type)
		set(style, type, selector);
	ATSUTextLayout layout = NULL;
	UniCharCount length = 9;
	ATSUTextMeasurement before = 0, after = 0, ascent, descent;
	ATSUCreateTextLayoutWithTextPtr(text, 0, 9, 9, 1, &length, &style, &layout);
	ATSUGetUnjustifiedBounds(layout, 0, 9, &before, &after, &ascent, &descent);
	ATSUDisposeTextLayout(layout);
	ATSUDisposeStyle(style);
	return after / 65536.0;
}

static void testLayout(ATSUFontID font, ATSUFontID openType)
{
	static const struct {
		ATSUFontFeatureType type;
		ATSUFontFeatureSelector selector;
		int width;
	} cases[] = {{0, 0, 461}, {1, 3, 441}, {1, 4, 481}, {6, 0, 481}, {6, 1, 461}, {10, 1, 481}, {10, 2, 482},
			{35, 2, 482}, {35, 4, 481}};
	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		double got = width(font, cases[i].type, cases[i].selector);
		if (got < cases[i].width - 0.1 || got > cases[i].width + 0.1) {
			printf("FAIL: width with feature %d,%d: %.2f, expected %d\n", cases[i].type, cases[i].selector, got,
					cases[i].width);
			failures++;
		}
	}
	expect("quirk_opentype_font_ignores_features", width(openType, 1, 3) == width(openType, 0, 0));
}

int main(int argc, char** argv)
{
	if (argc < 2) {
		printf("FAIL: no font directory given\n");
		return 1;
	}
	// before the first use of ATS, which reads the fonts once
	registerFont(argv[1], "DarlingFeatureTest");
	registerFont(argv[1], "DarlingDefaultTest");
	registerFont(argv[1], "DarlingOpenTypeTest");
	ATSUFontID font = fontNamed(CFSTR("DarlingFeatureTest-Regular")), other = fontNamed(CFSTR("DarlingDefaultTest-Regular"));
	expect("the fonts", font != kATSUInvalidFontID && other != kATSUInvalidFontID);

	testFont(font, other);
	testSettings(font);
	testCopies(font);
	testLayout(font, fontNamed(CFSTR("DarlingOpenTypeTest-Regular")));
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
