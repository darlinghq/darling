// Copyright (C) 2026 Lubos Dolezel
//
// Constant strings of the legacy (fragile) Objective-C runtime of 32-bit programs: the compiler lays out an
// @"..." literal as {isa, bytes, length} and points isa at the symbol _NSConstantStringClassReference, which
// Foundation provides and which stands for the NSConstantString class. A program built that way binds the symbol
// through its umbrella framework, so this program is linked against Cocoa only. It does not link if Cocoa does
// not re-export Foundation's symbol, and it fails if the symbol is not the class.
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>

extern void *_NSConstantStringClassReference;

struct ConstantString {
	void *isa;
	const char *bytes;
	unsigned int length;
};

static struct ConstantString plain = { &_NSConstantStringClassReference, "constant string", 15 };
static struct ConstantString empty = { &_NSConstantStringClassReference, "", 0 };

static int failures;

static void check(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSString *s = (NSString *)&plain;
	NSString *e = (NSString *)&empty;

	check("the isa is the NSConstantString class", (Class)plain.isa == [NSConstantString class]);
	check("class name", [NSStringFromClass([s class]) isEqualToString:@"NSConstantString"]);
	check("the class derives from NSString", [s isKindOfClass:[NSString class]]);
	check("length", [s length] == 15);
	check("empty length", [e length] == 0);
	check("characterAtIndex:", [s characterAtIndex:0] == 'c' && [s characterAtIndex:9] == 's');
	check("UTF8String", strcmp([s UTF8String], "constant string") == 0);
	check("isEqualToString: against a literal", [s isEqualToString:@"constant string"]);
	check("isEqualToString: against another string", ![s isEqualToString:@"constant"]);
	check("isEqual: from the other side", [@"constant string" isEqual:s]);
	check("hash agrees with an equal string", [s hash] == [[NSString stringWithUTF8String:"constant string"] hash]);
	check("substringWithRange:", [[s substringWithRange:NSMakeRange(0, 8)] isEqualToString:@"constant"]);
	check("stringByAppendingString:", [[s stringByAppendingString:@"!"] isEqualToString:@"constant string!"]);
	check("stringWithFormat: %@", [[NSString stringWithFormat:@"<%@>", s] isEqualToString:@"<constant string>"]);
	check("copy is the string itself", [s copy] == s);
	check("retain and release leave the string alone", [[s retain] autorelease] == s);
	[s release];
	check("still readable after release", [s length] == 15);
	check("usable as a dictionary key",
		[[NSDictionary dictionaryWithObject:@"v" forKey:s] objectForKey:@"constant string"] != nil);

	[pool release];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
