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

// ATSUI style objects: attributes (setting, getting, clearing, defaults and the errors of bad tags and sizes), copying
// styles and font variations. The behaviour is the documented one (ATSUI Reference, "Style Objects").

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

int main(void)
{
	ATSUStyle style = NULL, other = NULL, copy = NULL;
	expect("ATSUCreateStyle", ATSUCreateStyle(&style) == noErr && style != NULL);
	expect("ATSUCreateStyle without a place for it", ATSUCreateStyle(NULL) == paramErr);
	expect("ATSUCreateStyle again", ATSUCreateStyle(&other) == noErr && other != style);

	// Attributes
	Boolean bold = true, value = false;
	Fixed size = 18 << 16, gotSize = 0;
	ATSUAttributeTag tags[2] = {kATSUQDBoldfaceTag, kATSUSizeTag};
	ByteCount sizes[2] = {sizeof(bold), sizeof(size)};
	ATSUAttributeValuePtr values[2] = {&bold, &size};
	expect("ATSUSetAttributes", ATSUSetAttributes(style, 2, tags, sizes, values) == noErr);
	ByteCount actual = 0;
	expect("ATSUGetAttribute of a Boolean", ATSUGetAttribute(style, kATSUQDBoldfaceTag, sizeof(value), &value, &actual) == noErr
			&& value == true && actual == sizeof(value));
	expect("ATSUGetAttribute of a size", ATSUGetAttribute(style, kATSUSizeTag, sizeof(gotSize), &gotSize, &actual) == noErr
			&& gotSize == size && actual == sizeof(size));
	// An attribute that was not set gives its default and kATSUNotSetErr
	Boolean italic = true;
	expect("an attribute that is not set", ATSUGetAttribute(style, kATSUQDItalicTag, sizeof(italic), &italic, &actual) == kATSUNotSetErr
			&& italic == false && actual == sizeof(italic));
	Fixed defSize = 0;
	ATSUGetAttribute(other, kATSUSizeTag, sizeof(defSize), &defSize, &actual);
	expect("quirk_default_size_is_13", defSize == 13 << 16);
	RGBColor red = {0xFFFF, 0, 0}, color;
	ATSUAttributeTag colorTag = kATSUColorTag;
	ByteCount colorSize = sizeof(red);
	ATSUAttributeValuePtr colorValue = &red;
	expect("a color attribute", ATSUSetAttributes(style, 1, &colorTag, &colorSize, &colorValue) == noErr
			&& ATSUGetAttribute(style, kATSUColorTag, sizeof(color), &color, &actual) == noErr && color.red == 0xFFFF && color.blue == 0);

	// What is refused
	ATSUAttributeTag badTag = 9999;
	expect("a tag that is not a style attribute", ATSUSetAttributes(style, 1, &badTag, sizes, values) == kATSUInvalidAttributeTagErr);
	ATSUAttributeTag lineTag = kATSULineWidthTag;
	expect("a tag of a layout is not a style attribute", ATSUSetAttributes(style, 1, &lineTag, sizes + 1, values + 1) == kATSUInvalidAttributeTagErr);
	ByteCount wrongSize = 2;
	ATSUAttributeTag sizeTag = kATSUSizeTag;
	expect("a size that is not the tag's", ATSUSetAttributes(style, 1, &sizeTag, &wrongSize, values + 1) == kATSUInvalidAttributeSizeErr);
	expect("ATSUGetAttribute of a bad tag", ATSUGetAttribute(style, 9999, sizeof(value), &value, &actual) == kATSUInvalidAttributeTagErr);
	expect("a style that is not one", ATSUSetAttributes((ATSUStyle) NULL, 1, tags, sizes, values) == kATSUInvalidStyleErr);
	UInt32 custom = 77, gotCustom = 0;
	ATSUAttributeTag customTag = 0x20000;
	ByteCount customSize = sizeof(custom);
	ATSUAttributeValuePtr customValue = &custom;
	expect("a custom attribute of any size", ATSUSetAttributes(style, 1, &customTag, &customSize, &customValue) == noErr
			&& ATSUGetAttribute(style, customTag, sizeof(gotCustom), &gotCustom, &actual) == noErr && gotCustom == 77);

	// Which attributes are set
	ATSUAttributeInfo info[8];
	ItemCount count = 0;
	expect("ATSUGetAllAttributes", ATSUGetAllAttributes(style, info, 8, &count) == noErr && count == 4);
	int found = 0;
	for (ItemCount i = 0; i < count; i++)
		found |= info[i].fTag == kATSUSizeTag ? (info[i].fValueSize == 4 ? 1 : 0) : 0;
	expect("the tag and size of an attribute", found == 1);
	ATSUAttributeTag clear = kATSUQDBoldfaceTag;
	expect("ATSUClearAttributes", ATSUClearAttributes(style, 1, &clear) == noErr
			&& ATSUGetAttribute(style, kATSUQDBoldfaceTag, sizeof(value), &value, &actual) == kATSUNotSetErr);

	// Copies
	expect("ATSUCreateAndCopyStyle", ATSUCreateAndCopyStyle(style, &copy) == noErr);
	Boolean equal = false;
	expect("a copy is equal", ATSUCompareStyles(style, copy, &equal) == noErr && equal);
	Fixed newSize = 30 << 16;
	ATSUAttributeValuePtr newValue = &newSize;
	ATSUSetAttributes(copy, 1, &sizeTag, &customSize, &newValue);
	expect("a changed copy is not equal", ATSUCompareStyles(style, copy, &equal) == noErr && !equal);
	ATSUGetAttribute(style, kATSUSizeTag, sizeof(gotSize), &gotSize, &actual);
	expect("the copy is independent", gotSize == size);
	// Overwrite: the source's attributes win; underwrite: only what the destination lacks
	expect("ATSUOverwriteAttributes", ATSUOverwriteAttributes(copy, style) == noErr);
	ATSUGetAttribute(style, kATSUSizeTag, sizeof(gotSize), &gotSize, &actual);
	expect("overwritten", gotSize == newSize);
	ATSUSetAttributes(other, 1, &sizeTag, &customSize, values + 1);
	expect("ATSUUnderwriteAttributes", ATSUUnderwriteAttributes(copy, other) == noErr);
	ATSUGetAttribute(other, kATSUSizeTag, sizeof(gotSize), &gotSize, &actual);
	expect("underwrite keeps what is set", gotSize == size);
	expect("underwrite adds what is not", ATSUGetAttribute(other, kATSUColorTag, sizeof(color), &color, &actual) == noErr);
	expect("ATSUCopyAttributes", ATSUCopyAttributes(copy, other) == noErr && ATSUCompareStyles(copy, other, &equal) == noErr && equal);
	expect("ATSUClearStyle", ATSUClearStyle(other) == noErr && ATSUGetAllAttributes(other, info, 8, &count) == noErr && count == 0);

	// Font variations
	ATSUFontVariationAxis axes[2] = {'wght', 'wdth'};
	ATSUFontVariationValue vals[2] = {400 << 16, 100 << 16}, outValues[2];
	ATSUFontVariationAxis outAxes[2];
	ItemCount n = 0;
	expect("ATSUSetVariations", ATSUSetVariations(style, 2, axes, vals) == noErr);
	expect("ATSUGetAllFontVariations", ATSUGetAllFontVariations(style, 2, outAxes, outValues, &n) == noErr && n == 2
			&& outAxes[0] == 'wght' && outValues[0] == 400 << 16 && outAxes[1] == 'wdth');
	ATSUFontVariationValue one = 0;
	expect("ATSUGetFontVariationValue", ATSUGetFontVariationValue(style, 'wdth', &one) == noErr && one == 100 << 16);
	expect("a variation that was not set", ATSUGetFontVariationValue(style, 'slnt', &one) == kATSUNotSetErr);
	expect("ATSUClearFontVariations", ATSUClearFontVariations(style, 1, axes) == noErr
			&& ATSUGetAllFontVariations(style, 2, outAxes, outValues, &n) == noErr && n == 1 && outAxes[0] == 'wdth');

	expect("ATSUDisposeStyle", ATSUDisposeStyle(copy) == noErr);
	ATSUDisposeStyle(other);
	expect("ATSUDisposeStyle of the last one", ATSUDisposeStyle(style) == noErr);
	expect("a pointer that is no style", ATSUDisposeStyle(NULL) == kATSUInvalidStyleErr);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
