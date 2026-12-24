// Copyright (C) 2026 Lubos Dolezel
//
// Constant strings (CFSTR and @"") with characters that are not ASCII. The source is UTF-8; the compiler stores such
// literals as UTF-16 constant strings, which must read back as the same characters as a string made from the UTF-8 bytes
// at run time. Prints a line for each check and "PASS" (exit 0) or "FAIL" (exit 1).

#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

// Checks a constant string against its UTF-8 spelling and its expected UTF-16 code units.
static void expect_string(const char *name, CFStringRef s, const char *utf8, const UniChar *units, CFIndex count)
{
	char what[160];
	CFIndex length = CFStringGetLength(s);
	snprintf(what, sizeof(what), "%s: length %ld (expected %ld)", name, (long) length, (long) count);
	expect(what, length == count);

	UniChar buffer[64];
	CFIndex i;
	int same = length == count && count <= 64;
	if (same) {
		CFStringGetCharacters(s, CFRangeMake(0, count), buffer);
		same = memcmp(buffer, units, count * sizeof(UniChar)) == 0;
	}
	snprintf(what, sizeof(what), "%s: characters", name);
	expect(what, same);

	for (i = 0; i < count && i < length; i++) {
		if (CFStringGetCharacterAtIndex(s, i) != units[i]) {
			snprintf(what, sizeof(what), "%s: character %ld", name, (long) i);
			expect(what, 0);
		}
	}

	CFStringRef made = CFStringCreateWithCString(NULL, utf8, kCFStringEncodingUTF8);
	snprintf(what, sizeof(what), "%s: equal to the string made from UTF-8", name);
	expect(what, made && CFEqual(s, made) && CFHash(s) == CFHash(made));
	if (made)
		CFRelease(made);

	char back[256];
	snprintf(what, sizeof(what), "%s: UTF-8 round trip", name);
	expect(what, CFStringGetCString(s, back, sizeof(back), kCFStringEncodingUTF8) && strcmp(back, utf8) == 0);
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	static const UniChar ascii[] = { 'R', 'e', 'p', 'l', 'a', 'c', 'e' };
	static const UniChar latin1[] = { 'c', 'a', 'f', 0x00e9, ' ', 0x00bd };
	static const UniChar quotes[] = { 0x201c, 'a', 0x201d, ' ', 0x2018, 'b', 0x2019 };
	static const UniChar cjk[] = { 0x65e5, 0x672c, 0x8a9e };
	static const UniChar emoji[] = { 'x', 0xd83d, 0xde00, 'y' };

	expect_string("CFSTR ascii", CFSTR("Replace"), "Replace", ascii, 7);
	expect_string("CFSTR latin1", CFSTR("café ½"), "caf\xc3\xa9 \xc2\xbd", latin1, 6);
	expect_string("CFSTR quotes", CFSTR("“a” ‘b’"), "\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99",
		quotes, 7);
	expect_string("CFSTR cjk", CFSTR("日本語"), "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", cjk, 3);
	expect_string("CFSTR emoji", CFSTR("x😀y"), "x\xf0\x9f\x98\x80y", emoji, 4);

	expect_string("@ ascii", (CFStringRef) @"Replace", "Replace", ascii, 7);
	expect_string("@ latin1", (CFStringRef) @"café ½", "caf\xc3\xa9 \xc2\xbd", latin1, 6);
	expect_string("@ quotes", (CFStringRef) @"“a” ‘b’", "\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99",
		quotes, 7);
	expect_string("@ cjk", (CFStringRef) @"日本語", "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", cjk, 3);
	expect_string("@ emoji", (CFStringRef) @"x😀y", "x\xf0\x9f\x98\x80y", emoji, 4);

	// The same literal in two places is one object.
	expect("identical literals are one object", CFSTR("日本語") == CFSTR("日本語"));

	NSString *quoted = @"“a” ‘b’";
	expect("NSString length", [quoted length] == 7);
	expect("NSString characterAtIndex", [quoted characterAtIndex:0] == 0x201c && [quoted characterAtIndex:6] == 0x2019);
	expect("NSString isEqualToString", [quoted isEqualToString:[NSString stringWithUTF8String:
		"\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99"]]);
	expect("NSString UTF8String", strcmp([@"日本語" UTF8String], "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e") == 0);
	expect("NSString stringWithFormat", [[NSString stringWithFormat:@"%@ “%@”", @"café", @"x😀y"]
		isEqualToString:[NSString stringWithUTF8String:"caf\xc3\xa9 \xe2\x80\x9cx\xf0\x9f\x98\x80y\xe2\x80\x9d"]]);

	[pool release];
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
