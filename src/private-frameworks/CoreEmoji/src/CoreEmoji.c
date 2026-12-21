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

#include <CoreFoundation/CFRuntime.h>
#include <CoreEmoji/CoreEmoji.h>
#include <pthread.h>
#include <stdlib.h>
#include "CEMCore.h"

/* Decode a CFString to code points; unpaired surrogates become U+FFFD. Caller frees. */
static uint32_t* copyCodePoints(CFStringRef string, size_t* count)
{
	CFIndex length = CFStringGetLength(string);
	uint32_t* out = malloc(((size_t)length + 1) * sizeof(uint32_t));
	size_t n = 0;
	for (CFIndex i = 0; i < length; i++) {
		UniChar u = CFStringGetCharacterAtIndex(string, i);
		if (CFStringIsSurrogateHighCharacter(u) && i + 1 < length &&
		    CFStringIsSurrogateLowCharacter(CFStringGetCharacterAtIndex(string, i + 1))) {
			out[n++] = CFStringGetLongCharacterForSurrogatePair(u, CFStringGetCharacterAtIndex(string, i + 1));
			i++;
		} else if (CFStringIsSurrogateHighCharacter(u) || CFStringIsSurrogateLowCharacter(u)) {
			out[n++] = 0xFFFD;
		} else {
			out[n++] = u;
		}
	}
	*count = n;
	return out;
}

static CFStringRef createStringFromCodePoints(const uint32_t* c, size_t n)
{
	CFMutableStringRef s = CFStringCreateMutable(kCFAllocatorDefault, 0);
	for (size_t i = 0; i < n; i++) {
		UniChar buf[2];
		CFIndex units = 1;
		if (c[i] > 0xFFFF) {
			CFStringGetSurrogatePairForLongCharacter(c[i], buf);
			units = 2;
		} else {
			buf[0] = (UniChar)c[i];
		}
		CFStringAppendCharacters(s, buf, units);
	}
	return s;
}

Boolean CEMLongCharacterIsEmoji(UTF32Char character)
{
	return CEMCoreIsEmoji(character);
}

CFCharacterSetRef CEMCreateEmojiCharacterSet(void)
{
	CFMutableCharacterSetRef set = CFCharacterSetCreateMutable(kCFAllocatorDefault);
	for (size_t i = 0, n = CEMCoreRunCount(); i < n; i++) {
		uint32_t lo, hi;
		CEMCoreGetRun(i, &lo, &hi);
		if (CEMCoreIsEmoji(lo))
			CFCharacterSetAddCharactersInRange(set, CFRangeMake(lo, hi - lo + 1));
	}
	return set;
}

static CFCharacterSetRef sharedEmojiSet;

static void buildSharedEmojiSet(void)
{
	sharedEmojiSet = CEMCreateEmojiCharacterSet();
}

CFCharacterSetRef CEMGetSharedEmojiCharacterSet(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, buildSharedEmojiSet);
	return sharedEmojiSet;
}

Boolean CEMStringContainsEmoji(CFStringRef string)
{
	if (!string)
		return false;
	size_t n;
	uint32_t* c = copyCodePoints(string, &n);
	Boolean found = false;
	for (size_t i = 0; i < n && !found; i++)
		found = CEMCoreMatchSequence(c + i, n - i) != 0;
	free(c);
	return found;
}

Boolean CEMStringIsSingleEmoji(CFStringRef string)
{
	if (!string)
		return false;
	size_t n;
	uint32_t* c = copyCodePoints(string, &n);
	Boolean single = n > 0 && CEMCoreMatchSequence(c, n) == n;
	free(c);
	return single;
}

CFStringRef CEMCreateStringByStrippingEmojiCharacters(CFStringRef string)
{
	if (!string)
		return NULL;
	size_t n, kept = 0;
	uint32_t* c = copyCodePoints(string, &n);
	for (size_t i = 0; i < n;) {
		size_t len = CEMCoreMatchSequence(c + i, n - i);
		if (len) {
			i += len;
		} else {
			c[kept++] = c[i++];
		}
	}
	CFStringRef result = createStringFromCodePoints(c, kept);
	free(c);
	return result;
}

struct __CEMEmojiToken {
	CFRuntimeBase base;
	CFStringRef string;
};

static CFTypeID tokenTypeID;

static void tokenFinalize(CFTypeRef cf)
{
	CFRelease(((struct __CEMEmojiToken*)cf)->string);
}

static Boolean tokenEqual(CFTypeRef a, CFTypeRef b)
{
	return CFEqual(((struct __CEMEmojiToken*)a)->string, ((struct __CEMEmojiToken*)b)->string);
}

static CFHashCode tokenHash(CFTypeRef cf)
{
	return CFHash(((struct __CEMEmojiToken*)cf)->string);
}

static CFStringRef tokenCopyDescription(CFTypeRef cf)
{
	return CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("<CEMEmojiToken %@>"),
	    ((struct __CEMEmojiToken*)cf)->string);
}

static void registerTokenClass(void)
{
	static const CFRuntimeClass cls = {
		0, "CEMEmojiToken", NULL, NULL, tokenFinalize, tokenEqual, tokenHash, NULL, tokenCopyDescription,
	};
	tokenTypeID = _CFRuntimeRegisterClass(&cls);
}

CEMEmojiTokenRef CEMEmojiTokenCreateWithString(CFStringRef string)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerTokenClass);
	if (!string || !CEMStringIsSingleEmoji(string))
		return NULL;
	struct __CEMEmojiToken* token = (struct __CEMEmojiToken*)_CFRuntimeCreateInstance(
	    kCFAllocatorDefault, tokenTypeID, sizeof(struct __CEMEmojiToken) - sizeof(CFRuntimeBase), NULL);
	if (token)
		token->string = CFStringCreateCopy(kCFAllocatorDefault, string);
	return token;
}

CEMEmojiTokenRef CEMEmojiTokenCreateWithLongCharacter(UTF32Char character)
{
	uint32_t c = character;
	CFStringRef string = createStringFromCodePoints(&c, 1);
	CEMEmojiTokenRef token = CEMEmojiTokenCreateWithString(string);
	CFRelease(string);
	return token;
}

CFStringRef CEMEmojiTokenGetString(CEMEmojiTokenRef token)
{
	return token ? token->string : NULL;
}
