/* Copyright (C) 2026 Darling Developers. Guest test: dlopen the installed framework, check export
 * presence and the implemented behaviour. Build with the Darling toolchain, run inside a prefix. */
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	void* h = dlopen("/System/Library/PrivateFrameworks/CoreEmoji.framework/CoreEmoji", RTLD_NOW);
	if (!h) { printf("FAIL dlopen: %s\n", dlerror()); return 3; }
	Boolean (*isEmoji)(UTF32Char) = dlsym(h, "CEMLongCharacterIsEmoji");
	Boolean (*contains)(CFStringRef) = dlsym(h, "CEMStringContainsEmoji");
	Boolean (*isSingle)(CFStringRef) = dlsym(h, "CEMStringIsSingleEmoji");
	CFStringRef (*strip)(CFStringRef) = dlsym(h, "CEMCreateStringByStrippingEmojiCharacters");
	CFCharacterSetRef (*shared)(void) = dlsym(h, "CEMGetSharedEmojiCharacterSet");
	CFTypeRef (*tokenWithString)(CFStringRef) = dlsym(h, "CEMEmojiTokenCreateWithString");
	CFStringRef (*tokenString)(CFTypeRef) = dlsym(h, "CEMEmojiTokenGetString");
	if (!isEmoji || !contains || !isSingle || !strip || !shared || !tokenWithString || !tokenString) {
		printf("FAIL missing export\n");
		return 4;
	}
	CFStringRef grin = CFSTR("\xF0\x9F\x98\x80"), mixed = CFSTR("hi \xF0\x9F\x98\x80!");
	CHECK(isEmoji(0x1F600) && !isEmoji('a'));
	CHECK(contains(mixed) && !contains(CFSTR("plain")));
	CHECK(isSingle(grin) && !isSingle(mixed));
	CFStringRef stripped = strip(mixed);
	CHECK(CFEqual(stripped, CFSTR("hi !")));
	CHECK(CFCharacterSetIsLongCharacterMember(shared(), 0x1F600));
	CFTypeRef token = tokenWithString(grin);
	CHECK(token && CFEqual(tokenString(token), grin));
	CHECK(!tokenWithString(mixed));
	printf(failures ? "FAIL: %d\n" : "PASS: CoreEmoji\n", failures);
	return failures != 0;
}
