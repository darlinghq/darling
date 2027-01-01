// CFLAGS: -framework ApplicationServices
// Copyright (C) 2026 Lubos Dolezel
//
// The read-only functions of libFontRegistry and libFontParser, which Font Book imports, for a font of the system.
// The expected results are those of macOS 26.7.3, where this test passes too. Prints OK, or the failures with a
// non-zero status.
#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define REGISTRY "/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/" \
	"Versions/A/Resources/libFontRegistry.dylib"
#define PARSER "/System/Library/PrivateFrameworks/FontServices.framework/libFontParser.dylib"

static int failures;

static void expect(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static CFDictionaryRef (*copyProperties)(CFURLRef, CFSetRef, uint32_t);
static uint32_t (*getScope)(CFURLRef);

static CFURLRef withFragment(CFURLRef file, CFStringRef name)
{
	CFStringRef plain = CFURLGetString(file);
	CFRange hash = CFStringFind(plain, CFSTR("#"), 0);
	CFStringRef base = hash.location == kCFNotFound ? CFRetain(plain)
		: CFStringCreateWithSubstring(NULL, plain, CFRangeMake(0, hash.location));
	CFStringRef full = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@#postscript-name=%@"), base, name);
	return CFURLCreateWithString(NULL, full, NULL);
}

static CFSetRef set(CFStringRef first, CFStringRef second)
{
	const void* keys[] = {first, second};
	return CFSetCreate(NULL, keys, second ? 2 : 1, &kCFTypeSetCallBacks);
}

static void checkParser(CFStringRef name)
{
	void* library = dlopen(PARSER, RTLD_NOW);
	uint32_t (*protection)(void*) = library ? dlsym(library, "FPFontGetProtectionInfo") : NULL;
	void* (*parserFont)(CGFontRef) = dlsym(RTLD_DEFAULT, "CGFontGetParserFont");
	CGFontRef font = CGFontCreateWithFontName(name);
	expect(protection && parserFont && font, "the parser functions are there");
	if (!protection || !parserFont || !font)
		return;
	CFDataRef os2 = CGFontCopyTableForTag(font, 'OS/2');
	const UInt8* bytes = os2 && CFDataGetLength(os2) >= 10 ? CFDataGetBytePtr(os2) : NULL;
	uint32_t fsType = bytes ? bytes[8] << 8 | bytes[9] : 0;
	expect(protection(parserFont(font)) == fsType << 16, "the embedding bits of the font");
}

// a copy of the font file, so that the scope is that of its registration
static void checkRegistered(CFURLRef file, CFSetRef keys)
{
	char path[] = "/tmp/font_registry.XXXXXX.ttf";
	int out = mkstemps(path, 4);
	char source[PATH_MAX];
	int in = CFURLGetFileSystemRepresentation(file, true, (UInt8*) source, sizeof(source)) ? open(source, O_RDONLY) : -1;
	char buffer[65536];
	ssize_t got;
	while (in >= 0 && out >= 0 && (got = read(in, buffer, sizeof(buffer))) > 0)
		if (write(out, buffer, got) != got)
			break;
	close(in);
	close(out);
	CFURLRef copy = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
	CFArrayRef faces = CTFontManagerCreateFontDescriptorsFromURL(copy);
	expect(faces != NULL, "the copy is a font");
	if (faces)
	{
		CFURLRef face = withFragment(copy, CTFontDescriptorCopyAttribute(CFArrayGetValueAtIndex(faces, 0),
			kCTFontNameAttribute));
		static const struct { CTFontManagerScope scope; uint32_t bit; } scopes[] = {
			{kCTFontManagerScopeProcess, 1}, {kCTFontManagerScopeUser, 2}, {kCTFontManagerScopeSession, 4}};
		for (int i = 0; i < 3; i++)
		{
			expect(getScope(face) == 0, "the scope of an unregistered file");
			expect(CTFontManagerRegisterFontsForURL(copy, scopes[i].scope, NULL), "register the copy");
			expect(getScope(face) == scopes[i].bit, "the scope of a registered file");
			for (uint32_t mask = 1; mask <= 7; mask++)
			{
				CFDictionaryRef properties = copyProperties(face, keys, mask);
				int expected = mask & (scopes[i].scope == kCTFontManagerScopeProcess ? 1 : 2 | 4);
				expect(!properties == !expected, expected ? "the properties of a registered font"
					: "no properties in this scope");
				expect(!properties || CFDictionaryGetCount(properties) == 2, "both properties of a registered font");
			}
			CTFontManagerUnregisterFontsForURL(copy, scopes[i].scope, NULL);
		}
	}
	unlink(path);
}

int main(void)
{
	void* library = dlopen(REGISTRY, RTLD_NOW);
	if (!library)
	{
		printf("FAIL: %s\n", dlerror());
		return 1;
	}
	getScope = dlsym(library, "XTGetScopeForFont");
	copyProperties = dlsym(library, "XTCopyPropertiesForFont");
	CFStringRef* enabledKey = dlsym(library, "kXTFontPropertyEnabled");
	CFStringRef* familyKey = dlsym(library, "kXTFontPropertyFamilyName");
	if (!getScope || !copyProperties || !enabledKey || !familyKey)
	{
		printf("FAIL: missing symbols\n");
		return 1;
	}
	expect(CFEqual(*enabledKey, CFSTR("NSCTFontEnabledAttribute")), "kXTFontPropertyEnabled");
	expect(CFEqual(*familyKey, CFSTR("NSFontFamilyAttribute")), "kXTFontPropertyFamilyName");

	// a font file of the system, whatever it is
	CTFontCollectionRef collection = CTFontCollectionCreateFromAvailableFonts(NULL);
	CFArrayRef fonts = CTFontCollectionCreateMatchingFontDescriptors(collection);
	CFStringRef name = NULL, family = NULL;
	CFURLRef file = NULL;
	for (CFIndex i = 0; fonts && i < CFArrayGetCount(fonts) && !file; i++)
	{
		CTFontDescriptorRef font = CFArrayGetValueAtIndex(fonts, i);
		name = CTFontDescriptorCopyAttribute(font, kCTFontNameAttribute);
		family = CTFontDescriptorCopyAttribute(font, kCTFontFamilyNameAttribute);
		if (name && family && CFStringGetLength(family) && CFStringGetCharacterAtIndex(family, 0) != '.')
			file = CTFontDescriptorCopyAttribute(font, kCTFontURLAttribute);
	}
	if (!file)
	{
		printf("FAIL: no font\n");
		return 1;
	}

	CFURLRef face = withFragment(file, name);
	CFSetRef both = set(*enabledKey, *familyKey);
	expect(getScope(face) == 2, "the scope of an installed font");
	for (uint32_t scopes = 2; scopes <= 7; scopes++)
	{
		CFDictionaryRef properties = copyProperties(face, both, scopes);
		expect(properties && CFDictionaryGetCount(properties) == 2, "the properties of an installed font");
		if (!properties)
			continue;
		expect(CFDictionaryGetValue(properties, *enabledKey) == kCFBooleanTrue, "enabled is true");
		CFTypeRef found = CFDictionaryGetValue(properties, *familyKey);
		expect(found && CFEqual(found, family), "the family name");
	}
	expect(!copyProperties(face, both, 0), "no scope");
	expect(!copyProperties(face, both, 1), "an installed font is not one of the process");
	expect(!copyProperties(withFragment(file, CFSTR("NoSuchFontXq")), both, 6), "another font name");
	CFDictionaryRef known = copyProperties(face, set(CFSTR("NoSuchKeyXq"), *familyKey), 6);
	expect(known && CFDictionaryGetCount(known) == 1 && CFDictionaryContainsKey(known, *familyKey), "one unknown key");
	expect(!copyProperties(face, set(CFSTR("NoSuchKeyXq"), NULL), 6), "only an unknown key");
	CFDictionaryRef none = copyProperties(face, CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks), 6);
	expect(none && CFDictionaryGetCount(none) == 0, "no keys");

	CFURLRef missing = CFURLCreateWithString(NULL, CFSTR("file:///no/such/font.ttf#postscript-name=NoSuchFontXq"), NULL);
	expect(getScope(missing) == 0, "the scope of a missing file");
	expect(!copyProperties(missing, both, 7), "the properties of a missing file");

	checkRegistered(file, both);
	checkParser(name);
	if (failures)
		CFShow(file);
	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
