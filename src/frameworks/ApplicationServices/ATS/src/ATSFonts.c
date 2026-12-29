/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The fonts of Apple Type Services: font IDs, their names and variations, and the metrics of a font (ATSFont*,
// ATSUFont*). The fonts are those of Core Text. A font ID is the same value as an ATSFontRef and as a Font Manager FMFont.
// Reference: the ATSUI Reference ("Working With Fonts") and the ATS Reference.
#include "ATSInternal.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#ifndef __LP64__
#include <QD/QD.h>
#endif

static pthread_mutex_t gFontLock = PTHREAD_MUTEX_INITIALIZER;
static CFArrayRef gDescriptors;        // the fonts, sorted by PostScript name
static CFDictionaryRef gIDsByName;     // PostScript name -> CFNumber, the ID

static CFComparisonResult compareByName(const void *a, const void *b, void *context) {
	CFStringRef x = CTFontDescriptorCopyAttribute((CTFontDescriptorRef) a, kCTFontNameAttribute);
	CFStringRef y = CTFontDescriptorCopyAttribute((CTFontDescriptorRef) b, kCTFontNameAttribute);
	CFComparisonResult r = x && y ? CFStringCompare(x, y, 0) : (x ? kCFCompareGreaterThan : (y ? kCFCompareLessThan : kCFCompareEqualTo));
	if (x) CFRelease(x);
	if (y) CFRelease(y);
	return r;
}

static void buildRegistry(void) {
	CTFontCollectionRef collection = CTFontCollectionCreateFromAvailableFonts(NULL);
	CFArrayRef all = collection ? CTFontCollectionCreateMatchingFontDescriptors(collection) : NULL;
	if (collection)
		CFRelease(collection);
	if (!all)
		return;
	CFMutableArrayRef sorted = CFArrayCreateMutableCopy(kCFAllocatorDefault, 0, all);
	CFRelease(all);
	if (!sorted)
		return;
	CFArraySortValues(sorted, CFRangeMake(0, CFArrayGetCount(sorted)), compareByName, NULL);
	CFMutableDictionaryRef ids = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (CFIndex i = 0; ids && i < CFArrayGetCount(sorted); i++) {
		CFStringRef name = CTFontDescriptorCopyAttribute((CTFontDescriptorRef) CFArrayGetValueAtIndex(sorted, i), kCTFontNameAttribute);
		if (name) {
			SInt32 id = (SInt32) i + 1;
			CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &id);
			if (n && !CFDictionaryContainsKey(ids, name))
				CFDictionarySetValue(ids, name, n);
			if (n)
				CFRelease(n);
			CFRelease(name);
		}
	}
	gDescriptors = sorted;
	gIDsByName = ids;
}

static void ensureRegistry(void) {
	pthread_mutex_lock(&gFontLock);
	if (!gDescriptors)
		buildRegistry();
	pthread_mutex_unlock(&gFontLock);
}

CTFontDescriptorRef ATSFontDescriptorFromID(ATSUFontID id) {
	ensureRegistry();
	if (!gDescriptors || id == kATSUInvalidFontID || id > (ATSUFontID) CFArrayGetCount(gDescriptors))
		return NULL;
	return (CTFontDescriptorRef) CFArrayGetValueAtIndex(gDescriptors, id - 1);
}

ATSUFontID ATSFontIDFromCTFont(CTFontRef font) {
	ensureRegistry();
	CFStringRef name = font ? CTFontCopyPostScriptName(font) : NULL;
	ATSUFontID result = kATSUInvalidFontID;
	if (name && gIDsByName) {
		CFNumberRef n = CFDictionaryGetValue(gIDsByName, name);
		SInt32 id = 0;
		if (n && CFNumberGetValue(n, kCFNumberSInt32Type, &id))
			result = (ATSUFontID) id;
	}
	if (name)
		CFRelease(name);
	return result;
}

CFStringRef ATSFontCopyNameString(ATSUFontID id, FontNameCode code) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID(id);
	if (!d)
		return NULL;
	switch (code) {
		case kFontFamilyName: return CTFontDescriptorCopyAttribute(d, kCTFontFamilyNameAttribute);
		case kFontStyleName: return CTFontDescriptorCopyAttribute(d, kCTFontStyleNameAttribute);
		case kFontFullName: return CTFontDescriptorCopyAttribute(d, kCTFontDisplayNameAttribute);
		case kFontPostscriptName: return CTFontDescriptorCopyAttribute(d, kCTFontNameAttribute);
		case kFontCopyrightName: case kFontUniqueName: case kFontVersionName: {
			// the names that only the font itself has
			CTFontRef font = CTFontCreateWithFontDescriptor(d, 1.0, NULL);
			CFStringRef key = code == kFontCopyrightName ? kCTFontCopyrightNameKey : (code == kFontUniqueName ? kCTFontUniqueNameKey : kCTFontVersionNameKey);
			CFStringRef name = font ? CTFontCopyName(font, key) : NULL;
			if (font)
				CFRelease(font);
			return name;
		}
		default: return NULL;
	}
}

// ---------------------------------------------------------------- ATSFont

// The font of that name: the full name, the PostScript name or, failing both, the family name (its regular face).
ATSFontRef ATSFontFindFromName(CFStringRef iName, ATSOptionFlags iOptions) {
	ensureRegistry();
	if (!iName || !gDescriptors)
		return 0;
	static const FontNameCode order[3] = {kFontFullName, kFontPostscriptName, kFontFamilyName};
	for (int o = 0; o < 3; o++)
		for (CFIndex i = 0; i < CFArrayGetCount(gDescriptors); i++) {
			CFStringRef n = ATSFontCopyNameString((ATSUFontID) i + 1, order[o]);
			Boolean match = n && CFStringCompare(n, iName, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
			if (n)
				CFRelease(n);
			if (match)
				return (ATSFontRef) (i + 1);
		}
	return 0;
}

OSStatus ATSFontGetHorizontalMetrics(ATSFontRef iFont, ATSOptionFlags iOptions, ATSFontMetrics *oMetrics) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID(iFont);
	if (!oMetrics)
		return paramErr;
	if (!d)
		return kATSUInvalidFontErr;
	CTFontRef font = CTFontCreateWithFontDescriptor(d, 1.0, NULL);
	if (!font)
		return kATSUInvalidFontErr;
	CGRect box = CTFontGetBoundingBox(font);
	oMetrics->version = kATSFontMetricsCurrentVersion;
	oMetrics->ascent = (Float32) CTFontGetAscent(font);
	oMetrics->descent = -(Float32) CTFontGetDescent(font);
	oMetrics->leading = (Float32) CTFontGetLeading(font);
	UniChar x = 'x';
	CGGlyph glyph = 0;
	CGSize advance = CGSizeZero;
	if (CTFontGetGlyphsForCharacters(font, &x, &glyph, 1))
		CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
	oMetrics->avgAdvanceWidth = (Float32) advance.width;
	oMetrics->maxAdvanceWidth = (Float32) box.size.width;
	oMetrics->minLeftSideBearing = (Float32) box.origin.x;
	oMetrics->minRightSideBearing = (Float32) (box.origin.x + box.size.width);
	oMetrics->stemWidth = 0;
	oMetrics->stemHeight = 0;
	oMetrics->capHeight = (Float32) CTFontGetCapHeight(font);
	oMetrics->xHeight = (Float32) CTFontGetXHeight(font);
	oMetrics->italicAngle = (Float32) CTFontGetSlantAngle(font);
	oMetrics->underlinePosition = (Float32) CTFontGetUnderlinePosition(font);
	oMetrics->underlineThickness = (Float32) CTFontGetUnderlineThickness(font);
	CFRelease(font);
	return noErr;
}

// The font with that PostScript name, or kATSFontRefUnspecified. The name is compared exactly.
ATSFontRef ATSFontFindFromPostScriptName(CFStringRef iName, ATSOptionFlags iOptions) {
	ensureRegistry();
	if (!iName || !gIDsByName)
		return kATSFontRefUnspecified;
	CFNumberRef n = CFDictionaryGetValue(gIDsByName, iName);
	SInt32 id = 0;
	if (n && CFNumberGetValue(n, kCFNumberSInt32Type, &id))
		return (ATSFontRef) id;
	return kATSFontRefUnspecified;
}

// ---------------------------------------------------------------- ATSFontFamily

// A family reference of a 32-bit process is the Font Manager's family number (QD), so that both APIs name the same families
// with the same numbers. The 64-bit Font Manager calls do not exist: there the reference is the position of the family in
// the sorted list of the families Core Text has, plus one. A reference that names no family is -1 (kInvalidFontFamily).
// The results for a missing name pointer (noErr) and for the references 0 and an unknown number (paramErr) are those of
// macOS 26.7.3 (black-box observation; not documented).
#define kNoFamily ((ATSFontFamilyRef) -1)

#ifdef __LP64__
static CFComparisonResult compareFamilies(const void *a, const void *b, void *context) {
	return CFStringCompare((CFStringRef) a, (CFStringRef) b, 0);
}

static CFArrayRef copyFamilyNames(void) {
	CFArrayRef names = CTFontManagerCopyAvailableFontFamilyNames();
	if (!names)
		return NULL;
	CFMutableArrayRef sorted = CFArrayCreateMutableCopy(kCFAllocatorDefault, 0, names);
	CFRelease(names);
	CFArraySortValues(sorted, CFRangeMake(0, CFArrayGetCount(sorted)), compareFamilies, NULL);
	return sorted;
}

static ATSFontFamilyRef familyFromName(CFStringRef name) {
	ATSFontFamilyRef result = kNoFamily;
	CFArrayRef families = copyFamilyNames();
	for (CFIndex i = 0; families && i < CFArrayGetCount(families) && result == kNoFamily; i++)
		if (CFStringCompare(CFArrayGetValueAtIndex(families, i), name, kCFCompareCaseInsensitive) == kCFCompareEqualTo)
			result = (ATSFontFamilyRef) (i + 1);
	if (families)
		CFRelease(families);
	return result;
}

static CFStringRef copyFamilyName(ATSFontFamilyRef family) {
	CFStringRef result = NULL;
	CFArrayRef families = copyFamilyNames();
	if (families && family > 0 && family <= (ATSFontFamilyRef) CFArrayGetCount(families))
		result = CFRetain(CFArrayGetValueAtIndex(families, family - 1));
	if (families)
		CFRelease(families);
	return result;
}
#else
static ATSFontFamilyRef familyFromName(CFStringRef name) {
	Str255 pname;
	if (!CFStringGetPascalString(name, pname, sizeof(pname), kCFStringEncodingMacRoman))
		return kNoFamily;
	return (ATSFontFamilyRef) (SInt32) FMGetFontFamilyFromName(pname);
}

static CFStringRef copyFamilyName(ATSFontFamilyRef family) {
	Str255 name;
	if (family == 0 || (ATSFontFamilyRef) (SInt32) (SInt16) family != family
			|| FMGetFontFamilyName((FMFontFamily) family, name) != noErr)
		return NULL;
	return CFStringCreateWithPascalString(kCFAllocatorDefault, name, kCFStringEncodingMacRoman);
}
#endif

ATSFontFamilyRef ATSFontFamilyFindFromName(CFStringRef iName, ATSOptionFlags iOptions) {
	return iName ? familyFromName(iName) : kNoFamily;
}

OSStatus ATSFontFamilyGetName(ATSFontFamilyRef iFamily, ATSOptionFlags iOptions, CFStringRef *oName) {
	CFStringRef name = copyFamilyName(iFamily);
	if (!name)
		return paramErr;
	if (oName)
		*oName = name;
	else
		CFRelease(name);
	return noErr;
}

OSStatus ATSFontGetPostScriptName(ATSFontRef iFont, ATSOptionFlags iOptions, CFStringRef *oName) {
	if (!oName)
		return paramErr;
	CFStringRef name = ATSFontCopyNameString((ATSUFontID) iFont, kFontPostscriptName);
	if (!name)
		return kATSInvalidFontAccess;
	*oName = name;
	return noErr;
}

// The table (big endian, as in the font) from iOffset on. The documented two-call pattern works: a NULL ioBuffer
// only reports the size. The documentation is silent about an offset past the end of the table; it is paramErr here.
OSStatus ATSFontGetTable(ATSFontRef iFont, FourCharCode iTag, ByteOffset iOffset, ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID((ATSUFontID) iFont);
	if (!d)
		return kATSInvalidFontAccess;
	CTFontRef font = CTFontCreateWithFontDescriptor(d, 1.0, NULL);
	CFDataRef table = font ? CTFontCopyTable(font, (CTFontTableTag) iTag, kCTFontTableOptionNoOptions) : NULL;
	if (font)
		CFRelease(font);
	if (!table)
		return kATSInvalidFontTableAccess;
	OSStatus status = noErr;
	ByteCount size = (ByteCount) CFDataGetLength(table);
	if (iOffset > size) {
		status = paramErr;
	} else {
		ByteCount available = size - iOffset;
		ByteCount copied = 0;
		if (ioBuffer) {
			copied = available < iBufferSize ? available : iBufferSize;
			memcpy(ioBuffer, CFDataGetBytePtr(table) + iOffset, copied);
		} else {
			copied = available;
		}
		if (oSize)
			*oSize = copied;
	}
	CFRelease(table);
	return status;
}

// The generation count of the font database changes with every addition, removal or change of a font. The fonts are
// those of Core Text, read once (see ensureRegistry), and no ATS call changes them, so the count stays the same.
ATSGeneration ATSGetGeneration(void) {
	ensureRegistry();
	return 1;
}

// ---------------------------------------------------------------- font notifications

struct ATSFontNotificationRef_ {
	struct ATSFontNotificationRef_ *next;
	ATSNotificationCallback callback;
	void *refCon;
	ATSFontNotifyOption options;
};

static pthread_mutex_t gNotificationLock = PTHREAD_MUTEX_INITIALIZER;
static struct ATSFontNotificationRef_ *gSubscriptions;

// Subscribes to the changes of fonts and of the font directories. Nothing in this implementation changes them (see
// ATSGetGeneration), so a callback is never called; the subscription is kept until it is cancelled.
OSStatus ATSFontNotificationSubscribe(ATSNotificationCallback callback, ATSFontNotifyOption options, void *iRefcon, ATSFontNotificationRef *oNotificationRef) {
	if (!callback)
		return paramErr;
	struct ATSFontNotificationRef_ *s = calloc(1, sizeof(*s));
	if (!s)
		return memFullErr;
	s->callback = callback;
	s->refCon = iRefcon;
	s->options = options;
	pthread_mutex_lock(&gNotificationLock);
	s->next = gSubscriptions;
	gSubscriptions = s;
	pthread_mutex_unlock(&gNotificationLock);
	if (oNotificationRef)
		*oNotificationRef = s;
	return noErr;
}

OSStatus ATSFontNotificationUnsubscribe(ATSFontNotificationRef notificationRef) {
	OSStatus status = paramErr;
	if (!notificationRef)
		return paramErr;
	pthread_mutex_lock(&gNotificationLock);
	for (struct ATSFontNotificationRef_ **p = &gSubscriptions; *p; p = &(*p)->next) {
		if (*p == notificationRef) {
			*p = notificationRef->next;
			free(notificationRef);
			status = noErr;
			break;
		}
	}
	pthread_mutex_unlock(&gNotificationLock);
	return status;
}

// ---------------------------------------------------------------- ATSUI font lists

OSStatus ATSUFontCount(ItemCount *oFontCount) {
	ensureRegistry();
	if (!oFontCount)
		return paramErr;
	*oFontCount = gDescriptors ? (ItemCount) CFArrayGetCount(gDescriptors) : 0;
	return noErr;
}

OSStatus ATSUGetFontIDs(ATSUFontID oFontIDs[], ItemCount iArraySize, ItemCount *oFontCount) {
	ensureRegistry();
	ItemCount count = gDescriptors ? (ItemCount) CFArrayGetCount(gDescriptors) : 0;
	if (oFontCount)
		*oFontCount = count;
	for (ItemCount i = 0; oFontIDs && i < iArraySize && i < count; i++)
		oFontIDs[i] = i + 1;
	return noErr;
}

// ---------------------------------------------------------------- names
// The names of a font, in the order of the index that ATSUGetIndFontName takes: the copyright, family, style, unique, full,
// version and PostScript names, each for the Macintosh platform (Roman script, English) and for the Microsoft one (Unicode,
// American English). A font that has no name of a kind gives kATSUNoFontNameErr for its indexes.
static const FontNameCode kNameCodes[7] = {kFontCopyrightName, kFontFamilyName, kFontStyleName, kFontUniqueName, kFontFullName,
	kFontVersionName, kFontPostscriptName};
enum { kNameCount = 14, kMicrosoftScript = 1, kMicrosoftEnglish = 0x409 };

static void describeName(ItemCount index, FontNameCode *code, FontPlatformCode *platform, FontScriptCode *script, FontLanguageCode *language) {
	*code = kNameCodes[index / 2];
	if (index % 2 == 0) {
		*platform = kFontMacintoshPlatform;
		*script = kFontRomanScript;
		*language = kFontEnglishLanguage;
	} else {
		*platform = kFontMicrosoftPlatform;
		*script = kMicrosoftScript;
		*language = kMicrosoftEnglish;
	}
}

// The bytes of a name for a platform: the Macintosh one is MacRoman, the others are UTF-16 big-endian.
// The other names of a font, those of its features among them, are the records of its 'name' table, as they are there.
// Their indexes follow the fourteen above.
static uint16_t be16(const UInt8 *p) {
	return (uint16_t) (p[0] << 8 | p[1]);
}

static CFDataRef copyNameTable(ATSUFontID id) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID(id);
	CTFontRef font = d ? CTFontCreateWithFontDescriptor(d, 1.0, NULL) : NULL;
	CFDataRef table = font ? CTFontCopyTable(font, 'name', kCTFontTableOptionNoOptions) : NULL;
	if (font)
		CFRelease(font);
	return table;
}

struct NameRecord {
	FontNameCode code;
	FontPlatformCode platform;
	FontScriptCode script;
	FontLanguageCode language;
	const UInt8 *bytes;
	ByteCount length;
};

// The next of those records from *next on. Start with *next 0.
static Boolean otherName(CFDataRef table, ItemCount *next, struct NameRecord *record) {
	const UInt8 *bytes = table ? CFDataGetBytePtr(table) : NULL;
	size_t length = table ? (size_t) CFDataGetLength(table) : 0;
	if (length < 6)
		return false;
	size_t count = be16(bytes + 2), strings = be16(bytes + 4);
	while (*next < count && 6 + (size_t) (*next + 1) * 12 <= length) {
		const UInt8 *r = bytes + 6 + (size_t) (*next)++ * 12;
		size_t n = be16(r + 8), at = strings + be16(r + 10);
		record->code = be16(r + 6);
		Boolean standard = false;
		for (int i = 0; i < 7; i++)
			standard = standard || kNameCodes[i] == record->code;
		if (standard || at > length || n > length - at)
			continue;
		record->platform = be16(r);
		record->script = be16(r + 2);
		record->language = be16(r + 4);
		record->bytes = bytes + at;
		record->length = n;
		return true;
	}
	return false;
}

static void copyRecordOut(const struct NameRecord *record, ByteCount max, Ptr out, ByteCount *actual) {
	if (actual)
		*actual = record->length;
	if (out && max > 0)
		memcpy(out, record->bytes, record->length < max ? record->length : max);
}

static CFDataRef encodeName(CFStringRef s, FontPlatformCode platform) {
	if (platform == kFontMacintoshPlatform || platform == kFontNoPlatformCode)
		return CFStringCreateExternalRepresentation(kCFAllocatorDefault, s, kCFStringEncodingMacRoman, '?');
	return CFStringCreateExternalRepresentation(kCFAllocatorDefault, s, kCFStringEncodingUTF16BE, '?');
}

static OSStatus copyNameOut(CFStringRef s, FontPlatformCode platform, ByteCount max, Ptr out, ByteCount *actual) {
	CFDataRef data = encodeName(s, platform);
	if (!data)
		return kATSUNoFontNameErr;
	ByteCount n = (ByteCount) CFDataGetLength(data);
	if (actual)
		*actual = n;
	if (out && max > 0)
		memcpy(out, CFDataGetBytePtr(data), n < max ? n : max);
	CFRelease(data);
	return noErr;
}

OSStatus ATSUCountFontNames(ATSUFontID iFontID, ItemCount *oFontNameCount) {
	if (!oFontNameCount)
		return paramErr;
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	ItemCount count = kNameCount, next = 0;
	CFDataRef table = copyNameTable(iFontID);
	struct NameRecord record;
	while (otherName(table, &next, &record))
		count++;
	if (table)
		CFRelease(table);
	*oFontNameCount = count;
	return noErr;
}

OSStatus ATSUGetIndFontName(ATSUFontID iFontID, ItemCount iFontNameIndex, ByteCount iMaximumNameLength, Ptr oName,
		ByteCount *oActualNameLength, FontNameCode *oFontNameCode, FontPlatformCode *oFontNamePlatform,
		FontScriptCode *oFontNameScript, FontLanguageCode *oFontNameLanguage) {
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	if (iFontNameIndex >= kNameCount) {
		CFDataRef table = copyNameTable(iFontID);
		struct NameRecord record;
		ItemCount next = 0, index = kNameCount;
		OSStatus status = kATSUNoFontNameErr;
		while (status != noErr && otherName(table, &next, &record))
			if (index++ == iFontNameIndex) {
				copyRecordOut(&record, iMaximumNameLength, oName, oActualNameLength);
				if (oFontNameCode) *oFontNameCode = record.code;
				if (oFontNamePlatform) *oFontNamePlatform = record.platform;
				if (oFontNameScript) *oFontNameScript = record.script;
				if (oFontNameLanguage) *oFontNameLanguage = record.language;
				status = noErr;
			}
		if (table)
			CFRelease(table);
		return status;
	}
	FontNameCode code;
	FontPlatformCode platform;
	FontScriptCode script;
	FontLanguageCode language;
	describeName(iFontNameIndex, &code, &platform, &script, &language);
	CFStringRef s = ATSFontCopyNameString(iFontID, code);
	if (!s)
		return kATSUNoFontNameErr;
	OSStatus status = copyNameOut(s, platform, iMaximumNameLength, oName, oActualNameLength);
	CFRelease(s);
	if (oFontNameCode) *oFontNameCode = code;
	if (oFontNamePlatform) *oFontNamePlatform = platform;
	if (oFontNameScript) *oFontNameScript = script;
	if (oFontNameLanguage) *oFontNameLanguage = language;
	return status;
}

// The first name of the font that matches the code, platform, script and language, where the "no" constants match any.
OSStatus ATSUFindFontName(ATSUFontID iFontID, FontNameCode iFontNameType, FontPlatformCode iFontNamePlatform,
		FontScriptCode iFontNameScript, FontLanguageCode iFontNameLanguage, ByteCount iMaximumNameLength, Ptr oName,
		ByteCount *oActualNameLength, ItemCount *oFontNameIndex) {
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	for (ItemCount i = 0; i < kNameCount; i++) {
		FontNameCode code;
		FontPlatformCode platform;
		FontScriptCode script;
		FontLanguageCode language;
		describeName(i, &code, &platform, &script, &language);
		if ((iFontNameType != kFontNoNameCode && iFontNameType != code) ||
				(iFontNamePlatform != kFontNoPlatformCode && iFontNamePlatform != platform) ||
				(iFontNameScript != kFontNoScriptCode && iFontNameScript != script) ||
				(iFontNameLanguage != kFontNoLanguageCode && iFontNameLanguage != language))
			continue;
		CFStringRef s = ATSFontCopyNameString(iFontID, code);
		if (!s)
			continue;
		OSStatus status = copyNameOut(s, platform, iMaximumNameLength, oName, oActualNameLength);
		CFRelease(s);
		if (oFontNameIndex)
			*oFontNameIndex = i;
		return status;
	}
	CFDataRef table = copyNameTable(iFontID);
	struct NameRecord record;
	ItemCount next = 0, index = kNameCount;
	OSStatus status = kATSUNoFontNameErr;
	while (status != noErr && otherName(table, &next, &record)) {
		if ((iFontNameType == kFontNoNameCode || iFontNameType == record.code) &&
				(iFontNamePlatform == kFontNoPlatformCode || iFontNamePlatform == record.platform) &&
				(iFontNameScript == kFontNoScriptCode || iFontNameScript == record.script) &&
				(iFontNameLanguage == kFontNoLanguageCode || iFontNameLanguage == record.language)) {
			copyRecordOut(&record, iMaximumNameLength, oName, oActualNameLength);
			if (oFontNameIndex)
				*oFontNameIndex = index;
			status = noErr;
		}
		index++;
	}
	if (table)
		CFRelease(table);
	return status;
}

// The font that has the name. The bytes are read as the platform says; kFontNoNameCode compares with every kind of name.
OSStatus ATSUFindFontFromName(const void *iName, ByteCount iNameLength, FontNameCode iFontNameCode,
		FontPlatformCode iFontNamePlatform, FontScriptCode iFontNameScript, FontLanguageCode iFontNameLanguage,
		ATSUFontID *oFontID) {
	if (oFontID)
		*oFontID = kATSUInvalidFontID;
	if (!iName || !oFontID)
		return paramErr;
	CFStringEncoding encoding = (iFontNamePlatform == kFontMacintoshPlatform || iFontNamePlatform == kFontNoPlatformCode)
		? kCFStringEncodingMacRoman : kCFStringEncodingUTF16BE;
	CFStringRef name = CFStringCreateWithBytes(kCFAllocatorDefault, iName, (CFIndex) iNameLength, encoding, false);
	if (!name)
		return kATSUInvalidFontErr;
	ensureRegistry();
	ATSUFontID found = kATSUInvalidFontID;
	for (CFIndex i = 0; gDescriptors && !found && i < CFArrayGetCount(gDescriptors); i++)
		for (int k = 0; !found && k < 7; k++) {
			if (iFontNameCode != kFontNoNameCode && iFontNameCode != kNameCodes[k])
				continue;
			CFStringRef n = ATSFontCopyNameString((ATSUFontID) i + 1, kNameCodes[k]);
			if (n && CFStringCompare(n, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo)
				found = (ATSUFontID) i + 1;
			if (n)
				CFRelease(n);
		}
	CFRelease(name);
	*oFontID = found;
	return found ? noErr : kATSUInvalidFontErr;
}

// ---------------------------------------------------------------- variations

// ---------------------------------------------------------------- features
// The feature types and selectors of a font are those Core Text reads from its 'feat' table. A font without that table
// has none here.
// QUIRK: a type the font does not have has no selectors, without an error, and oIsMutuallyExclusive stays as it was; a
// name code that there is not gives kATSUNotSetErr and leaves oNameCode alone. Not documented. Evidence: black-box
// observation on Mac OS X 10.14.4 (i386 and x86_64, tier 2) with a font made for it.
// Test: tests/src/atsui_font_features.c (quirk_unknown_type_and_selector)

static CFArrayRef copyFeatures(ATSUFontID id, OSStatus *status) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID(id);
	*status = d ? noErr : kATSUInvalidFontErr;
	CTFontRef font = d ? CTFontCreateWithFontDescriptor(d, 1.0, NULL) : NULL;
	CFDataRef table = font ? CTFontCopyTable(font, 'feat', kCTFontTableOptionNoOptions) : NULL;
	CFArrayRef features = table ? CTFontCopyFeatures(font) : NULL;
	if (table)
		CFRelease(table);
	if (font)
		CFRelease(font);
	return features;
}

static SInt32 numberIn(CFDictionaryRef dictionary, CFStringRef key) {
	CFNumberRef number = dictionary ? CFDictionaryGetValue(dictionary, key) : NULL;
	SInt32 value = 0;
	if (number)
		CFNumberGetValue(number, kCFNumberSInt32Type, &value);
	return value;
}

// The entry of the array whose identifier under the key is the given one, or NULL
static CFDictionaryRef entryWith(CFArrayRef entries, CFStringRef key, UInt16 identifier) {
	for (CFIndex i = 0; entries && i < CFArrayGetCount(entries); i++) {
		CFDictionaryRef entry = CFArrayGetValueAtIndex(entries, i);
		if (numberIn(entry, key) == identifier)
			return entry;
	}
	return NULL;
}

Boolean ATSFontFeatureIsExclusive(ATSUFontID id, ATSUFontFeatureType type) {
	OSStatus status;
	CFArrayRef features = copyFeatures(id, &status);
	CFDictionaryRef feature = entryWith(features, kCTFontFeatureTypeIdentifierKey, type);
	Boolean exclusive = feature && CFDictionaryContainsKey(feature, kCTFontFeatureTypeExclusiveKey);
	if (features)
		CFRelease(features);
	return exclusive;
}

OSStatus ATSUCountFontFeatureTypes(ATSUFontID iFontID, ItemCount *oTypeCount) {
	if (!oTypeCount)
		return paramErr;
	return ATSUGetFontFeatureTypes(iFontID, 0, NULL, oTypeCount);
}

OSStatus ATSUGetFontFeatureTypes(ATSUFontID iFontID, ItemCount iMaximumTypes, ATSUFontFeatureType oTypes[],
		ItemCount *oActualTypeCount) {
	OSStatus status;
	CFArrayRef features = copyFeatures(iFontID, &status);
	if (status != noErr)
		return status;
	ItemCount count = features ? (ItemCount) CFArrayGetCount(features) : 0;
	for (ItemCount i = 0; oTypes && i < count && i < iMaximumTypes; i++)
		oTypes[i] = (ATSUFontFeatureType) numberIn(CFArrayGetValueAtIndex(features, i), kCTFontFeatureTypeIdentifierKey);
	if (oActualTypeCount)
		*oActualTypeCount = count;
	if (features)
		CFRelease(features);
	return noErr;
}

OSStatus ATSUCountFontFeatureSelectors(ATSUFontID iFontID, ATSUFontFeatureType iType, ItemCount *oSelectorCount) {
	if (!oSelectorCount)
		return paramErr;
	return ATSUGetFontFeatureSelectors(iFontID, iType, 0, NULL, NULL, oSelectorCount, NULL);
}

OSStatus ATSUGetFontFeatureSelectors(ATSUFontID iFontID, ATSUFontFeatureType iType, ItemCount iMaximumSelectors,
		ATSUFontFeatureSelector oSelectors[], Boolean oSelectorIsOnByDefault[], ItemCount *oActualSelectorCount,
		Boolean *oIsMutuallyExclusive) {
	OSStatus status;
	CFArrayRef features = copyFeatures(iFontID, &status);
	if (status != noErr)
		return status;
	CFDictionaryRef feature = entryWith(features, kCTFontFeatureTypeIdentifierKey, iType);
	CFArrayRef selectors = feature ? CFDictionaryGetValue(feature, kCTFontFeatureTypeSelectorsKey) : NULL;
	ItemCount count = selectors ? (ItemCount) CFArrayGetCount(selectors) : 0;
	for (ItemCount i = 0; i < count && i < iMaximumSelectors; i++) {
		CFDictionaryRef selector = CFArrayGetValueAtIndex(selectors, i);
		if (oSelectors)
			oSelectors[i] = (ATSUFontFeatureSelector) numberIn(selector, kCTFontFeatureSelectorIdentifierKey);
		if (oSelectorIsOnByDefault)
			oSelectorIsOnByDefault[i] = CFDictionaryContainsKey(selector, kCTFontFeatureSelectorDefaultKey);
	}
	if (oActualSelectorCount)
		*oActualSelectorCount = count;
	if (oIsMutuallyExclusive && feature)
		*oIsMutuallyExclusive = CFDictionaryContainsKey(feature, kCTFontFeatureTypeExclusiveKey);
	if (features)
		CFRelease(features);
	return noErr;
}

// kATSUNoSelector asks for the name of the type.
OSStatus ATSUGetFontFeatureNameCode(ATSUFontID iFontID, ATSUFontFeatureType iType, ATSUFontFeatureSelector iSelector,
		FontNameCode *oNameCode) {
	if (!oNameCode)
		return paramErr;
	OSStatus status;
	CFArrayRef features = copyFeatures(iFontID, &status);
	if (status != noErr)
		return status;
	CFDictionaryRef entry = entryWith(features, kCTFontFeatureTypeIdentifierKey, iType);
	CFStringRef key = CFSTR("CTFeatureTypeNameID");
	if (entry && iSelector != kATSUNoSelector) {
		entry = entryWith(CFDictionaryGetValue(entry, kCTFontFeatureTypeSelectorsKey), kCTFontFeatureSelectorIdentifierKey, iSelector);
		key = CFSTR("CTFeatureSelectorNameID");
	}
	if (entry)
		*oNameCode = (FontNameCode) numberIn(entry, key);
	if (features)
		CFRelease(features);
	return entry ? noErr : kATSUNotSetErr;
}

static CFArrayRef copyAxes(ATSUFontID id) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID(id);
	CTFontRef font = d ? CTFontCreateWithFontDescriptor(d, 12.0, NULL) : NULL;
	CFArrayRef axes = font ? CTFontCopyVariationAxes(font) : NULL;
	if (font)
		CFRelease(font);
	return axes;
}

OSStatus ATSUCountFontVariations(ATSUFontID iFontID, ItemCount *oVariationCount) {
	if (!oVariationCount)
		return paramErr;
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	CFArrayRef axes = copyAxes(iFontID);
	*oVariationCount = axes ? (ItemCount) CFArrayGetCount(axes) : 0;
	if (axes)
		CFRelease(axes);
	return noErr;
}

static Fixed fixedFromNumber(CFNumberRef n) {
	double v = 0;
	if (n)
		CFNumberGetValue(n, kCFNumberDoubleType, &v);
	return (Fixed) (v * 65536.0 + (v < 0 ? -0.5 : 0.5));
}

OSStatus ATSUGetIndFontVariation(ATSUFontID iFontID, ItemCount iVariationIndex, ATSUFontVariationAxis *oATSUFontVariationAxis,
		ATSUFontVariationValue *oMinimumValue, ATSUFontVariationValue *oMaximumValue, ATSUFontVariationValue *oDefaultValue) {
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	CFArrayRef axes = copyAxes(iFontID);
	if (!axes || iVariationIndex >= (ItemCount) CFArrayGetCount(axes)) {
		if (axes)
			CFRelease(axes);
		return paramErr;
	}
	CFDictionaryRef axis = CFArrayGetValueAtIndex(axes, iVariationIndex);
	SInt32 identifier = 0;
	CFNumberRef n = CFDictionaryGetValue(axis, kCTFontVariationAxisIdentifierKey);
	if (n)
		CFNumberGetValue(n, kCFNumberSInt32Type, &identifier);
	if (oATSUFontVariationAxis) *oATSUFontVariationAxis = (ATSUFontVariationAxis) identifier;
	if (oMinimumValue) *oMinimumValue = fixedFromNumber(CFDictionaryGetValue(axis, kCTFontVariationAxisMinimumValueKey));
	if (oMaximumValue) *oMaximumValue = fixedFromNumber(CFDictionaryGetValue(axis, kCTFontVariationAxisMaximumValueKey));
	if (oDefaultValue) *oDefaultValue = fixedFromNumber(CFDictionaryGetValue(axis, kCTFontVariationAxisDefaultValueKey));
	CFRelease(axes);
	return noErr;
}

// The named instances of variable fonts are not available from Core Text: no font has any.
OSStatus ATSUCountFontInstances(ATSUFontID iFontID, ItemCount *oInstances) {
	if (!oInstances)
		return paramErr;
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	*oInstances = 0;
	return noErr;
}

OSStatus ATSUGetFontInstance(ATSUFontID iFontID, ItemCount iFontInstanceIndex, ItemCount iMaximumVariations,
		ATSUFontVariationAxis oAxes[], ATSUFontVariationValue oValues[], ItemCount *oActualVariationCount) {
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	return paramErr; // there are no instances to ask for
}

OSStatus ATSUGetFontInstanceNameCode(ATSUFontID iFontID, ItemCount iInstanceIndex, FontNameCode *oNameCode) {
	if (!ATSFontDescriptorFromID(iFontID))
		return kATSUInvalidFontErr;
	return paramErr;
}

// ---------------------------------------------------------------- FOND families (the Font Manager of QuickDraw)
#ifndef __LP64__
enum { kFondBold = 1, kFondItalic = 2 };

// The font of the family with the QuickDraw style (bold and italic): the family name comes from the Font Manager.
OSStatus ATSUFONDtoFontID(short iFONDNumber, Style iFONDStyle, ATSUFontID *oFontID) {
	if (!oFontID)
		return paramErr;
	*oFontID = kATSUInvalidFontID;
	Str255 name;
	GetFontName(iFONDNumber, name);
	if (name[0] == 0)
		return kATSUNoCorrespondingFontErr;
	CFStringRef family = CFStringCreateWithPascalString(kCFAllocatorDefault, name, kCFStringEncodingMacRoman);
	CTFontSymbolicTraits traits = ((iFONDStyle & kFondBold) ? kCTFontBoldTrait : 0) | ((iFONDStyle & kFondItalic) ? kCTFontItalicTrait : 0);
	CTFontRef base = family ? CTFontCreateWithName(family, 12.0, NULL) : NULL;
	CTFontRef styled = base && traits ? CTFontCreateCopyWithSymbolicTraits(base, 12.0, NULL, traits, traits) : NULL;
	ATSUFontID id = ATSFontIDFromCTFont(styled ? styled : base);
	if (styled) CFRelease(styled);
	if (base) CFRelease(base);
	if (family) CFRelease(family);
	*oFontID = id;
	return id ? noErr : kATSUNoCorrespondingFontErr;
}

OSStatus ATSUFontIDtoFOND(ATSUFontID iFontID, short *oFONDNumber, Style *oFONDStyle) {
	CTFontDescriptorRef d = ATSFontDescriptorFromID(iFontID);
	if (!d)
		return kATSUInvalidFontErr;
	CFStringRef family = CTFontDescriptorCopyAttribute(d, kCTFontFamilyNameAttribute);
	Str255 name;
	short fond = 0;
	if (family && CFStringGetPascalString(family, name, sizeof(name), kCFStringEncodingMacRoman))
		GetFNum(name, &fond);
	if (family)
		CFRelease(family);
	CTFontRef font = CTFontCreateWithFontDescriptor(d, 12.0, NULL);
	CTFontSymbolicTraits traits = font ? CTFontGetSymbolicTraits(font) : 0;
	if (font)
		CFRelease(font);
	if (oFONDNumber) *oFONDNumber = fond;
	if (oFONDStyle) *oFONDStyle = (Style) (((traits & kCTFontBoldTrait) ? kFondBold : 0) | ((traits & kCTFontItalicTrait) ? kFondItalic : 0));
	return noErr;
}

// ---------------------------------------------------------------- Font Manager: family instances
// The Font Manager's font numbers are the ATS font IDs: a font family number and a style (a FOND) make one font, and a font
// is one instance of a family (Fonts.h, "Working With Fonts and Font Families").
OSStatus FMGetFontFromFontFamilyInstance(FMFontFamily iFontFamily, FMFontStyle iStyle, FMFont *oFont, FMFontStyle *oIntrinsicStyle) {
	if (!oFont)
		return paramErr;
	OSStatus status = ATSUFONDtoFontID(iFontFamily, (Style) iStyle, oFont);
	if (status != noErr)
		return status;
	short fond;
	Style intrinsic = 0;
	if (oIntrinsicStyle && ATSUFontIDtoFOND(*oFont, &fond, &intrinsic) == noErr)
		*oIntrinsicStyle = (FMFontStyle) intrinsic;
	return noErr;
}

OSStatus FMGetFontFamilyInstanceFromFont(FMFont iFont, FMFontFamily *oFontFamily, FMFontStyle *oStyle) {
	short fond = 0;
	Style style = 0;
	OSStatus status = ATSUFontIDtoFOND(iFont, &fond, &style);
	if (status != noErr)
		return status;
	if (oFontFamily) *oFontFamily = fond;
	if (oStyle) *oStyle = style;
	return noErr;
}
#endif
