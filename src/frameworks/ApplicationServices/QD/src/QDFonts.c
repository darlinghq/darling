/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The Font Manager of QuickDraw (32-bit only, as on macOS): the table of font families and the calls that read it,
// GetFNum, GetFontName, RealFont, GetSysFont, GetAppFont and the family iterator (FMCreateFontFamilyIterator,
// FMGetNextFontFamily, FMGetFontFamilyFromName, FMGetFontFamilyName, FMGetFontFamilyTextEncoding).
// The families are the font families the Core Text font manager has: one family number per family name, assigned
// from the name so that it is the same in every process and run as long as the set of installed families is. Family
// 0 stands for the system font and 1 for the application font. Family numbers are signed 16-bit values; -1 is
// kInvalidFontFamily. Families whose name cannot be written as a Mac OS Roman Pascal string have no number.
// A font family resource ('FOND') in the resource chain (the System resources of a classic application, or an application's own
// file) is a family too, with the resource's ID as its number and the resource's name as its name, and it comes first: the Font
// Manager of the classic Mac OS knew the families by their 'FOND' resources, and QuickDraw draws with the bitmap fonts they name
// (QDBitmapFont.c). In particular a 'FOND' 0 makes its family the system font.
// A family of the older kind, with bitmap fonts but no 'FOND' resource, is known the same way by its font name resource (a 'FONT'
// resource of size 0).
// SetOutlinePreferred and SetPreserveGlyph keep the Font Manager's two settings, both off at launch. With the first on, an
// outline font is used where a family has both an outline and a bitmap font of the size. The second is only kept: the
// outlines are never scaled to fit the ascent and descent, which is what preserving the glyphs' shape asks for.
// Reference: Inside Macintosh: Text, "Font Manager"; Fonts.h.
#ifndef __LP64__

#include <CarbonCore/Files.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFURLAccess.h>
#include <CoreText/CoreText.h>
#include <QD/QD.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "QDPortPrivate.h"
#include <CarbonCore/LowMem.h>

bool _QDFamilyName(short familyID, Str255 name);

enum {
	kQDInvalidFontFamily = -1,
	kFamilyTextEncoding = 0x20000,   // the encoding of every family: Unicode-capable, Roman script
};

struct Family {
	CFStringRef name;
	SInt16 id;
	unsigned char pname[256];
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct Family *g_families;   // sorted by id
static size_t g_count;
static bool g_built;

// QUIRK: four families keep the classic family numbers that Inside Macintosh gives them (Geneva 3, Monaco 4,
// Courier 22, Symbol 23) when they are installed; every other installed family has a number derived from its
// name. Not documented for the numbers of other families. Evidence: black-box observation on macOS 10.14.4 i386
// (tier 2): GetFNum gave 3, 4, 22 and 23 for these and large arbitrary numbers (not 20 for Times, 21 for
// Helvetica or 13 for Zapf Dingbats) for the others.
// Test: test_quirk_classic_family_numbers in tests/src/qd_font_families.c
static const struct { const char *name; SInt16 id; } kClassic[] = { {"geneva", 3}, {"monaco", 4}, {"courier", 22}, {"symbol", 23} };

static int compareFamilyID(const void *a, const void *b)
{
	SInt16 x = ((const struct Family *) a)->id, y = ((const struct Family *) b)->id;
	return x < y ? -1 : x > y;
}

static int compareNames(const void *a, const void *b)
{
	return (int) CFStringCompare(*(CFStringRef const *) a, *(CFStringRef const *) b, kCFCompareCaseInsensitive);
}

// The numbers a derived family number can take: not the classic and reserved ones (-1 to 1023) and not the script
// ranges of FOND numbers (16384 and up)
enum { kNegativeNumbers = 32767, kPositiveNumbers = 15360 };

static SInt16 numberFromSlot(uint32_t slot)
{
	slot %= kNegativeNumbers + kPositiveNumbers;
	return slot < kNegativeNumbers ? (SInt16) (-32768 + (int) slot) : (SInt16) (1024 + (int) (slot - kNegativeNumbers));
}

static bool numberUsed(const struct Family *families, size_t count, SInt16 id)
{
	for (size_t i = 0; i < count; i++)
		if (families[i].id == id)
			return true;
	return false;
}

static void freeTable(struct Family *families, size_t count)
{
	for (size_t i = 0; i < count; i++)
		CFRelease(families[i].name);
	free(families);
}

static void rebuild(void)
{
	CFArrayRef available = CTFontManagerCopyAvailableFontFamilyNames();
	CFIndex n = available ? CFArrayGetCount(available) : 0;
	CFStringRef *names = malloc(sizeof(CFStringRef) * (n ? n : 1));
	size_t count = 0;

	for (CFIndex i = 0; i < n; i++) {
		CFStringRef name = CFArrayGetValueAtIndex(available, i);
		unsigned char pname[256];
		// the classic calls name families in Mac OS Roman, up to 255 bytes; a family that has no such name is left out
		if (CFStringGetLength(name) > 0 && CFStringGetCharacterAtIndex(name, 0) != '.' && CFStringGetPascalString(name, pname, sizeof(pname), kCFStringEncodingMacRoman))
			names[count++] = name;
	}
	// sorted by name, so that the numbers do not depend on the order the font manager answers in
	qsort(names, count, sizeof(CFStringRef), compareNames);
	struct Family *families = calloc(count ? count : 1, sizeof(struct Family));

	for (size_t i = 0; i < count; i++) {
		struct Family *f = &families[i];
		f->name = CFStringCreateCopy(NULL, names[i]);
		CFStringGetPascalString(f->name, f->pname, sizeof(f->pname), kCFStringEncodingMacRoman);
		for (size_t c = 0; c < sizeof(kClassic) / sizeof(kClassic[0]); c++) {
			CFStringRef classic = CFStringCreateWithCString(NULL, kClassic[c].name, kCFStringEncodingASCII);
			if (CFStringCompare(f->name, classic, kCFCompareCaseInsensitive) == kCFCompareEqualTo)
				f->id = kClassic[c].id;
			CFRelease(classic);
		}
	}
	// the other families get numbers from a hash of the lower-case name (FNV-1a), stepping on when one is taken
	for (size_t i = 0; i < count; i++) {
		struct Family *f = &families[i];
		if (f->id)
			continue;
		uint32_t slot = 2166136261u;
		for (unsigned k = 1; k <= f->pname[0]; k++) {
			unsigned char ch = f->pname[k];
			if (ch >= 'A' && ch <= 'Z')
				ch += 'a' - 'A';
			slot = (slot ^ ch) * 16777619u;
		}
		while (numberUsed(families, count, numberFromSlot(slot)))
			slot++;
		f->id = numberFromSlot(slot);
	}
	qsort(families, count, sizeof(struct Family), compareFamilyID);
	free(names);
	if (available)
		CFRelease(available);
	struct Family *old = g_families;
	size_t oldCount = g_count;
	g_families = families;
	g_count = count;
	g_built = true;
	freeTable(old, oldCount);
}

static void ensureBuilt(void)
{
	if (!g_built)
		rebuild();
}

static const struct Family *findByID(SInt16 id)
{
	for (size_t i = 0; i < g_count; i++)
		if (g_families[i].id == id)
			return &g_families[i];
	return NULL;
}

static const struct Family *findByName(ConstStr255Param name)
{
	if (!name)
		return NULL;
	CFStringRef wanted = CFStringCreateWithPascalString(NULL, name, kCFStringEncodingMacRoman);
	const struct Family *found = NULL;

	if (!wanted)
		return NULL;
	for (size_t i = 0; i < g_count && !found; i++)
		if (CFStringCompare(g_families[i].name, wanted, kCFCompareCaseInsensitive) == kCFCompareEqualTo)
			found = &g_families[i];
	CFRelease(wanted);
	return found;
}

// A family that has no 'FOND' resource is named by its font name resource: the 'FONT' resource of size 0 of the family, whose ID is
// 128 times the family number (so the families 0 to 255 can have one) and whose name is the family name; it holds no font (Inside
// Macintosh volume I, "The Font Manager", font numbers and font resources; Inside Macintosh: Text, "Font Manager").
enum { kFontIDsPerFamily = 128, kLastFontNameFamily = 255 };

// The name of the 'FOND' resource of the family number in the resource chain, else of its font name resource; false if there is
// none (or it has no name)
static bool chainFamilyName(short familyID, Str255 name)
{
	Handle fond = GetResource('FOND', familyID);
	short id;
	ResType type;

	if (!fond && familyID >= 0 && familyID <= kLastFontNameFamily)
		fond = GetResource('FONT', (short) (familyID * kFontIDsPerFamily));
	if (!fond)
		return false;
	name[0] = 0;
	GetResInfo(fond, &id, &type, name);
	return name[0] != 0;
}

// The number of the family whose 'FOND' resource in the resource chain has the name, else whose font name resource has it; false if
// none has
static bool chainFamilyNumber(ConstStr255Param name, short *familyID)
{
	Handle fond = name && name[0] ? GetNamedResource('FOND', name) : NULL;
	short id;
	ResType type;
	Str255 found;

	if (fond) {
		GetResInfo(fond, &id, &type, found);
		*familyID = id;
		return true;
	}
	Handle font = name && name[0] ? GetNamedResource('FONT', name) : NULL;
	if (!font)
		return false;
	GetResInfo(font, &id, &type, found);
	if (id < 0 || id % kFontIDsPerFamily != 0)  // the font of a size, not the name of a family
		return false;
	*familyID = (short) (id / kFontIDsPerFamily);
	return true;
}

// The family name of a user interface font as a Pascal string, false if it has none
static bool uiFontFamily(CTFontUIFontType type, Str255 out)
{
	CTFontRef font = CTFontCreateUIFontForLanguage(type, 12, NULL);
	CFStringRef family = font ? CTFontCopyFamilyName(font) : NULL;
	bool ok = family && CFStringGetPascalString(family, out, 256, kCFStringEncodingMacRoman);

	if (family)
		CFRelease(family);
	if (font)
		CFRelease(font);
	return ok;
}

// The number of a user interface font's family, the fallback if the family is not in the table
static SInt16 uiFontNumber(CTFontUIFontType type, SInt16 fallback)
{
	Str255 name;
	SInt16 result = fallback;

	if (!uiFontFamily(type, name))
		return fallback;
	pthread_mutex_lock(&g_lock);
	ensureBuilt();
	const struct Family *f = findByName(name);
	if (f)
		result = f->id;
	pthread_mutex_unlock(&g_lock);
	return result;
}

static Boolean g_outlinePreferred, g_preserveGlyph;

void SetOutlinePreferred(Boolean outlinePreferred) { g_outlinePreferred = outlinePreferred != false; }
Boolean GetOutlinePreferred(void) { return g_outlinePreferred; }
void SetPreserveGlyph(Boolean preserveGlyph) { g_preserveGlyph = preserveGlyph != false; }
Boolean GetPreserveGlyph(void) { return g_preserveGlyph; }

Boolean QDOutlineChosenFor(short familyID)
{
	Str255 name;

	if (!g_outlinePreferred || !_QDFamilyName(familyID, name))
		return false;
	pthread_mutex_lock(&g_lock);
	ensureBuilt();
	Boolean outline = findByName(name) != NULL;
	pthread_mutex_unlock(&g_lock);
	return outline;
}

void QDFontFamiliesFlush(void)
{
	pthread_mutex_lock(&g_lock);
	g_built = false;
	pthread_mutex_unlock(&g_lock);
}

short GetSysFont(void)
{
	Str255 name;

	if (chainFamilyName(0, name))
		return 0;
	return uiFontNumber(kCTFontUIFontSystem, 0);
}

short GetAppFont(void)
{
	Str255 name;

	if (chainFamilyName(1, name))
		return 1;
	return uiFontNumber(kCTFontUIFontApplication, 1);
}

// The name of a family number as a Pascal string; 0 and 1 are the system and the application font. Not for others than
// the callers in this file and QDText.c.
bool _QDFamilyName(short familyID, Str255 name)
{
	bool found = false;

	if (chainFamilyName(familyID, name))
		return true;
	name[0] = 0;
	if (familyID == 0 || familyID == 1) {
		short number = familyID == 0 ? GetSysFont() : GetAppFont();
		if (number != familyID) {
			pthread_mutex_lock(&g_lock);
			ensureBuilt();
			const struct Family *f = findByID(number);
			if (f) {
				memcpy(name, f->pname, f->pname[0] + 1);
				found = true;
			}
			pthread_mutex_unlock(&g_lock);
			if (found)
				return true;
		}
		return uiFontFamily(familyID == 0 ? kCTFontUIFontSystem : kCTFontUIFontApplication, name);
	}
	pthread_mutex_lock(&g_lock);
	ensureBuilt();
	const struct Family *f = findByID(familyID);
	if (f) {
		memcpy(name, f->pname, f->pname[0] + 1);
		found = true;
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

void GetFNum(ConstStr255Param name, short *familyID)
{
	if (!familyID)
		return;
	*familyID = 0;
	if (!name || chainFamilyNumber(name, familyID))
		return;
	pthread_mutex_lock(&g_lock);
	ensureBuilt();
	const struct Family *f = findByName(name);
	if (f)
		*familyID = f->id;
	pthread_mutex_unlock(&g_lock);
}

void GetFontName(short familyID, Str255 name)
{
	if (!name)
		return;
	_QDFamilyName(familyID, name);
}

Boolean RealFont(short fontNum, short size)
{
	Str255 name;

	(void) size;
	return _QDFamilyName(fontNum, name);
}

// The Font Manager's generation count, which changes when fonts or font families are added, removed or changed (Font
// Manager Reference). It starts at 0, which is what a process that changes no fonts gets on Mojave 10.14.4 i386 (observed).
static FMGeneration g_generation;

short GetDefFontSize(void)
{
	short size = LMGetSysFontSize();
	return size ? size : 13; // Mac OS X 10.14.4 answers 13
}

FMGeneration FMGetGeneration(void)
{
	return __atomic_load_n(&g_generation, __ATOMIC_RELAXED);
}

// FMActivateFonts and FMDeactivateFonts add the fonts of a file to the fonts there are, and take them away again (Font Manager
// Reference). They are registered with Core Text for this process. The Font Manager's global context would show them to the
// other processes too, which Core Text here cannot do: the calling process has them all the same. A filter is not applied.
// The error of a file that is missing, holds no font or was not activated is an inference from the name of the constant:
// the documentation gives none.
static OSStatus changeFonts(const FSSpec *container, bool activate)
{
	FSRef ref;

	if (!container)
		return paramErr;
	if (FSpMakeFSRef(container, &ref) != noErr)
		return kFMFontContainerAccessErr;

	CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
	if (!url)
		return kFMFontContainerAccessErr;

	bool done = activate ? CTFontManagerRegisterFontsForURL(url, kCTFontManagerScopeProcess, NULL)
		: CTFontManagerUnregisterFontsForURL(url, kCTFontManagerScopeProcess, NULL);

	CFRelease(url);
	if (!done)
		return kFMFontContainerAccessErr;
	__atomic_add_fetch(&g_generation, 1, __ATOMIC_RELAXED);
	QDFontFamiliesFlush();
	return noErr;
}

OSStatus FMActivateFonts(const FSSpec *iFontContainer, const FMFilter *iFilter, void *iRefCon, OptionBits iOptions)
{
	(void) iFilter; (void) iRefCon; (void) iOptions;
	return changeFonts(iFontContainer, true);
}

OSStatus FMDeactivateFonts(const FSSpec *iFontContainer, const FMFilter *iFilter, void *iRefCon, OptionBits iOptions)
{
	(void) iFilter; (void) iRefCon; (void) iOptions;
	return changeFonts(iFontContainer, false);
}

OSStatus FMGetFontFamilyName(FMFontFamily iFontFamily, Str255 oName)
{
	if (!oName)
		return paramErr;
	return _QDFamilyName(iFontFamily, oName) ? noErr : kFMInvalidFontFamilyErr;
}

FMFontFamily FMGetFontFamilyFromName(ConstStr255Param iName)
{
	FMFontFamily result = kQDInvalidFontFamily;
	short chained;

	if (!iName)
		return result;
	if (chainFamilyNumber(iName, &chained))
		return chained;
	pthread_mutex_lock(&g_lock);
	ensureBuilt();
	const struct Family *f = findByName(iName);
	if (f)
		result = f->id;
	pthread_mutex_unlock(&g_lock);
	return result;
}

OSStatus FMGetFontFamilyTextEncoding(FMFontFamily iFontFamily, UInt32 *oTextEncoding)
{
	Str255 name;

	if (!oTextEncoding)
		return paramErr;
	if (!_QDFamilyName(iFontFamily, name))
		return kFMInvalidFontFamilyErr;
	*oTextEncoding = kFamilyTextEncoding;
	return noErr;
}

// The iterator keeps a copy of the family numbers as they were when it was made or reset
#define ITERATOR_MAGIC 0x464d4954
struct IteratorState {
	UInt32 magic;
	UInt32 index;
	UInt32 count;
	SInt16 *numbers;
};

static OSStatus fillIterator(FMFontFamilyIterator *it, bool refresh)
{
	struct IteratorState *s = (struct IteratorState *) it;
	pthread_mutex_lock(&g_lock);
	if (refresh)
		rebuild();
	else
		ensureBuilt();
	SInt16 *numbers = malloc(sizeof(SInt16) * (g_count ? g_count : 1));
	if (!numbers) {
		pthread_mutex_unlock(&g_lock);
		return memFullErr;
	}
	for (size_t i = 0; i < g_count; i++)
		numbers[i] = g_families[i].id;
	s->count = (UInt32) g_count;
	pthread_mutex_unlock(&g_lock);
	free(s->numbers);
	s->numbers = numbers;
	s->index = 0;
	s->magic = ITERATOR_MAGIC;
	return noErr;
}

OSStatus FMCreateFontFamilyIterator(const FMFilter *iFilter, void *iRefCon, OptionBits iOptions, FMFontFamilyIterator *ioIterator)
{
	(void) iFilter; (void) iRefCon; (void) iOptions;
	if (!ioIterator)
		return paramErr;
	memset(ioIterator, 0, sizeof(*ioIterator));
	return fillIterator(ioIterator, true);
}

OSStatus FMResetFontFamilyIterator(const FMFilter *iFilter, void *iRefCon, OptionBits iOptions, FMFontFamilyIterator *ioIterator)
{
	(void) iFilter; (void) iRefCon; (void) iOptions;
	if (!ioIterator || ((struct IteratorState *) ioIterator)->magic != ITERATOR_MAGIC)
		return paramErr;
	return fillIterator(ioIterator, true);
}

OSStatus FMGetNextFontFamily(FMFontFamilyIterator *ioIterator, FMFontFamily *oFontFamily)
{
	struct IteratorState *s = (struct IteratorState *) ioIterator;

	if (!ioIterator || !oFontFamily || s->magic != ITERATOR_MAGIC)
		return paramErr;
	if (s->index >= s->count)
		return kFMIterationCompleted;
	*oFontFamily = s->numbers[s->index++];
	return noErr;
}

OSStatus FMDisposeFontFamilyIterator(FMFontFamilyIterator *ioIterator)
{
	struct IteratorState *s = (struct IteratorState *) ioIterator;

	if (!ioIterator || s->magic != ITERATOR_MAGIC)
		return paramErr;
	free(s->numbers);
	memset(ioIterator, 0, sizeof(*ioIterator));
	return noErr;
}

#endif
