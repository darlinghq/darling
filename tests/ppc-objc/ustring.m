// Copyright (C) 2026 Lubos Dolezel
//
// The constant strings of darling-ustring.h (DARLING_USTR, DARLING_CFSTR) with characters that are not ASCII: in
// expressions, as arguments, in the initializers of static variables, as keys. Each must read back as the same characters
// as the string made from its UTF-8 bytes at run time, and behave as a constant string (retain and release change
// nothing). The source is UTF-8. Prints a line for each check and "PASS" (exit 0) or "FAIL" (exit 1).
//
// ppc: tests/ppc-objc/build.sh (writes <output>-ustring); with GCC the macros build UTF-16 constant strings.
// x86_64 and i386: scripts/guest-cc.sh -a x86_64 -o ustring -I src/include tests/ppc-objc/ustring.m -framework Foundation;
// with clang the macros are @"..." and CFSTR("...").

#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>
#include "darling-ustring.h"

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
	expect(what, made && CFEqual(s, made) && CFEqual(made, s) && CFHash(s) == CFHash(made));
	if (made)
		CFRelease(made);

	char back[256];
	snprintf(what, sizeof(what), "%s: UTF-8 round trip", name);
	expect(what, CFStringGetCString(s, back, sizeof(back), kCFStringEncodingUTF8) && strcmp(back, utf8) == 0);

	snprintf(what, sizeof(what), "%s: a CFString", name);
	expect(what, CFGetTypeID(s) == CFStringGetTypeID());
}

// Statics initialized with the macros
static NSString *const fileQuotes = DARLING_USTR("“a” ‘b’");
static const CFStringRef fileCJK = DARLING_CFSTR("日本語");
static const struct {
	const char *utf8;
	NSString *string;
} table[] = {
	{ "\xe2\x80\xa6", DARLING_USTR("…") },
	{ "\xe2\x8c\x98", DARLING_USTR("\u2318") },
	{ "Save\xe2\x80\xa6", DARLING_USTR("Save…") },
};

static NSString *passThrough(NSString *s)
{
	return s;
}

static NSString *localStatic(void)
{
	static NSString *s = DARLING_USTR("Don’t Save");
	return s;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	static const UniChar ascii[] = { 'R', 'e', 'p', 'l', 'a', 'c', 'e' };
	static const UniChar latin1[] = { 'c', 'a', 'f', 0x00e9, ' ', 0x00bd };
	static const UniChar quotes[] = { 0x201c, 'a', 0x201d, ' ', 0x2018, 'b', 0x2019 };
	static const UniChar cjk[] = { 0x65e5, 0x672c, 0x8a9e };
	static const UniChar emoji[] = { 'x', 0xd83d, 0xde00, 'y' };
	static const UniChar arrows[] = { 0x25b2, 0x25bc, 0x25c0, 0x25b6, 0x21e5 };
	static const UniChar dontSave[] = { 'D', 'o', 'n', 0x2019, 't', ' ', 'S', 'a', 'v', 'e' };
	static const UniChar empty[] = { 0 };

	expect_string("CFSTR ascii", DARLING_CFSTR("Replace"), "Replace", ascii, 7);
	expect_string("CFSTR latin1", DARLING_CFSTR("café ½"), "caf\xc3\xa9 \xc2\xbd", latin1, 6);
	expect_string("CFSTR quotes", DARLING_CFSTR("“a” ‘b’"),
		"\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99", quotes, 7);
	expect_string("CFSTR cjk", DARLING_CFSTR("日本語"), "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", cjk, 3);
	expect_string("CFSTR emoji", DARLING_CFSTR("x😀y"), "x\xf0\x9f\x98\x80y", emoji, 4);
	expect_string("CFSTR empty", DARLING_CFSTR(""), "", empty, 0);

	expect_string("@ ascii", (CFStringRef) DARLING_USTR("Replace"), "Replace", ascii, 7);
	expect_string("@ latin1", (CFStringRef) DARLING_USTR("café ½"), "caf\xc3\xa9 \xc2\xbd", latin1, 6);
	expect_string("@ quotes", (CFStringRef) DARLING_USTR("“a” ‘b’"),
		"\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99", quotes, 7);
	expect_string("@ cjk", (CFStringRef) DARLING_USTR("日本語"), "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", cjk, 3);
	expect_string("@ emoji", (CFStringRef) DARLING_USTR("x😀y"), "x\xf0\x9f\x98\x80y", emoji, 4);
	expect_string("@ escapes", (CFStringRef) DARLING_USTR("\u25b2\u25bc\u25c0\u25b6\u21e5"),
		"\xe2\x96\xb2\xe2\x96\xbc\xe2\x97\x80\xe2\x96\xb6\xe2\x87\xa5", arrows, 5);
	expect_string("@ concatenated", (CFStringRef) DARLING_USTR("Don’t" " Save"), "Don\xe2\x80\x99t Save", dontSave, 10);

	// statics and arguments
	expect_string("static NSString", (CFStringRef) fileQuotes,
		"\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99", quotes, 7);
	expect_string("static CFStringRef", fileCJK, "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", cjk, 3);
	expect_string("function static", (CFStringRef) localStatic(), "Don\xe2\x80\x99t Save", dontSave, 10);
	expect("function static is one object", localStatic() == localStatic());
	expect_string("argument", (CFStringRef) passThrough(DARLING_USTR("x😀y")), "x\xf0\x9f\x98\x80y", emoji, 4);
	unsigned i;
	for (i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
		char name[32];
		snprintf(name, sizeof(name), "static table %u", i);
		expect(name, [table[i].string isEqualToString:[NSString stringWithUTF8String:table[i].utf8]]);
	}

	// a constant string: retain and release change nothing, copies are equal, the class is a string class
	NSString *quoted = DARLING_USTR("“a” ‘b’");
	NSUInteger count = [quoted retainCount];
	CFIndex j;
	for (j = 0; j < 3; j++)
		CFRetain((CFStringRef) quoted);
	for (j = 0; j < 6; j++)
		CFRelease((CFStringRef) quoted);
	[[quoted retain] release];
	[quoted release];
	[quoted autorelease];
	expect("retain and release change nothing", [quoted retainCount] == count && [quoted length] == 7);
	expect("isKindOfClass NSString", [quoted isKindOfClass:[NSString class]]);
	NSString *copied = [quoted copy];
	expect("copy is equal", [copied isEqualToString:quoted]);
	[copied release];
	NSMutableString *mutableCopy = [quoted mutableCopy];
	[mutableCopy appendString:DARLING_USTR("…")];
	expect("mutableCopy", [mutableCopy length] == 8 && [mutableCopy characterAtIndex:7] == 0x2026);
	[mutableCopy release];

	expect("NSString length", [quoted length] == 7);
	expect("NSString characterAtIndex", [quoted characterAtIndex:0] == 0x201c && [quoted characterAtIndex:6] == 0x2019);
	expect("NSString isEqualToString", [quoted isEqualToString:[NSString stringWithUTF8String:
		"\xe2\x80\x9c" "a" "\xe2\x80\x9d \xe2\x80\x98" "b" "\xe2\x80\x99"]]);
	expect("NSString UTF8String", strcmp([DARLING_USTR("日本語") UTF8String], "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e") == 0);
	expect("NSString stringWithFormat", [[NSString stringWithFormat:DARLING_USTR("%@ “%@”"), DARLING_USTR("café"),
		DARLING_USTR("x😀y")] isEqualToString:[NSString stringWithUTF8String:
		"caf\xc3\xa9 \xe2\x80\x9cx\xf0\x9f\x98\x80y\xe2\x80\x9d"]]);

	// as a dictionary key and a localization key (no table has it: the key comes back)
	NSDictionary *dictionary = [NSDictionary dictionaryWithObject:@"v" forKey:DARLING_USTR("Save…")];
	expect("dictionary key", [[dictionary objectForKey:[NSString stringWithUTF8String:"Save\xe2\x80\xa6"]] isEqual:@"v"]);
	NSString *localized = [[NSBundle mainBundle] localizedStringForKey:DARLING_USTR("Don’t Save") value:nil table:nil];
	expect("localization key", [localized isEqualToString:[NSString stringWithUTF8String:"Don\xe2\x80\x99t Save"]]);

	[pool release];
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
