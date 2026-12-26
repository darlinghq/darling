/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

/* libFontRegistry: the private font registry functions that Font Book imports. No header or documentation describes
   them; what is here was measured on macOS 26.7.3 by calling them, and tests/src/font_registry.c checks it there too. */

#include <CoreFoundation/CoreFoundation.h>
#include <CoreText/CoreText.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const CFStringRef kXTFontPropertyEnabled = CFSTR("NSCTFontEnabledAttribute");
const CFStringRef kXTFontPropertyFamilyName = CFSTR("NSFontFamilyAttribute");

/* Scopes are bits here, unlike CTFontManagerScope. */
enum
{
	scopeProcess = 1,
	scopeUser = 2,
	scopeSession = 4,
};

uint32_t XTGetScopeForFont(CFURLRef url)
{
	switch (CTFontManagerGetScopeForURL(url))
	{
		case kCTFontManagerScopeProcess: return scopeProcess;
		case kCTFontManagerScopeUser: return scopeUser;
		case kCTFontManagerScopeSession: return scopeSession;
		default: return 0;
	}
}

/* A registered font reports its path with the symbolic links resolved, which the caller's URL need not have. The paths
   as written come first: a link in /Volumes/SystemRoot to an absolute path of the host does not resolve here. */
static int isSameFile(CFURLRef first, CFURLRef second)
{
	char a[PATH_MAX], b[PATH_MAX], resolvedA[PATH_MAX], resolvedB[PATH_MAX];
	if (!first || !second || !CFURLGetFileSystemRepresentation(first, true, (UInt8*) a, sizeof(a))
		|| !CFURLGetFileSystemRepresentation(second, true, (UInt8*) b, sizeof(b)))
		return 0;
	return strcmp(a, b) == 0 || (realpath(a, resolvedA) && realpath(b, resolvedB) && strcmp(resolvedA, resolvedB) == 0);
}

/* The face of the file at url that has the PostScript name in the URL's fragment ("postscript-name=<name>"), if it is
   among the fonts. */
static CTFontDescriptorRef copyDescriptor(CFURLRef url)
{
	static const CFStringRef prefix = CFSTR("postscript-name=");
	CFStringRef fragment = CFURLCopyFragment(url, CFSTR(""));
	CTFontDescriptorRef found = NULL;
	if (fragment && CFStringHasPrefix(fragment, prefix))
	{
		CFIndex start = CFStringGetLength(prefix);
		CFStringRef name = CFStringCreateWithSubstring(NULL, fragment,
			CFRangeMake(start, CFStringGetLength(fragment) - start));
		CFDictionaryRef wanted = CFDictionaryCreate(NULL, (const void**) &kCTFontNameAttribute, (const void**) &name, 1,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFSetRef mandatory = CFSetCreate(NULL, (const void**) &kCTFontNameAttribute, 1, &kCFTypeSetCallBacks);
		CTFontDescriptorRef query = CTFontDescriptorCreateWithAttributes(wanted);
		CFArrayRef matches = CTFontDescriptorCreateMatchingFontDescriptors(query, mandatory);
		for (CFIndex i = 0; matches && !found && i < CFArrayGetCount(matches); i++)
		{
			CTFontDescriptorRef match = CFArrayGetValueAtIndex(matches, i);
			CFURLRef matchURL = CTFontDescriptorCopyAttribute(match, kCTFontURLAttribute);
			if (isSameFile(matchURL, url))
				found = (CTFontDescriptorRef) CFRetain(match);
			if (matchURL)
				CFRelease(matchURL);
		}
		if (matches)
			CFRelease(matches);
		CFRelease(query);
		CFRelease(mandatory);
		CFRelease(wanted);
		CFRelease(name);
	}
	if (fragment)
		CFRelease(fragment);
	return found;
}

/* The values of the font descriptor attributes in keys, for a font in one of the scopes; a key without a value is left
   out. NULL if there is no such font, or if there are keys and none has a value. The process scope has the fonts registered
   for the process, the user and the session scope both have all others. Font Book passes user | session and a fourth
   argument, 1, that changed nothing.
   Differences: macOS also finds a disabled font, with 0 as its enabled value; this gives NULL. Enabled is a CFBoolean here,
   on macOS often the CFNumber 1. The other values are those of Darling's CoreText: the URL has no fragment, there is no format,
   and whether the font was downloaded has a value. */
CFDictionaryRef XTCopyPropertiesForFont(CFURLRef url, CFSetRef keys, uint32_t scopes)
{
	uint32_t scope = XTGetScopeForFont(url);
	if (!scope || !(scopes & (scope == scopeProcess ? scopeProcess : scopeUser | scopeSession)))
		return NULL;
	CTFontDescriptorRef descriptor = copyDescriptor(url);
	if (!descriptor)
		return NULL;

	CFMutableDictionaryRef properties = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFIndex count = CFSetGetCount(keys);
	CFStringRef names[count + 1];
	CFSetGetValues(keys, (const void**) names);
	for (CFIndex i = 0; i < count; i++)
	{
		/* Darling's CoreText has no value for the enabled attribute; a disabled font is not found above. */
		CFTypeRef value = CFEqual(names[i], kXTFontPropertyEnabled) ? CFRetain(kCFBooleanTrue)
			: CTFontDescriptorCopyAttribute(descriptor, names[i]);
		if (value)
		{
			CFDictionarySetValue(properties, names[i], value);
			CFRelease(value);
		}
	}
	CFRelease(descriptor);
	if (count && !CFDictionaryGetCount(properties))
	{
		CFRelease(properties);
		return NULL;
	}
	return properties;
}

/* The arguments of these are not known well enough: they are the ones that change the installed fonts, and
   XTRemoveFonts deletes font files. A call says so and stops instead of pretending to have worked. */
#define FONT_REGISTRY_FAIL_LOUD(name) \
	void name(void) \
	{ \
		fprintf(stderr, "libFontRegistry: " #name " is not implemented\n"); \
		abort(); \
	}

FONT_REGISTRY_FAIL_LOUD(XTDisableFonts)
FONT_REGISTRY_FAIL_LOUD(XTEnableFonts)
FONT_REGISTRY_FAIL_LOUD(XTInstallFonts2)
FONT_REGISTRY_FAIL_LOUD(XTRegisterFont2)
FONT_REGISTRY_FAIL_LOUD(XTRegisterFonts2)
FONT_REGISTRY_FAIL_LOUD(XTRemoveFonts)
FONT_REGISTRY_FAIL_LOUD(XTRestoreDefaultFonts2)
