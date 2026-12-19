// CFLAGS: -F/System/Library/PrivateFrameworks -framework TextInput -framework Foundation
/*
 * Copyright (C) 2026 Darling Team
 *
 * Black-box contract tests for TIKeyboardShortcut in TextInput.framework
 * matching macOS 26.1 arm64 X52 probe observations.
 */
#import <Foundation/Foundation.h>
#import <TextInput/TextInput.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
#if !__has_feature(objc_arc)
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
#endif

	Class cls = NSClassFromString(@"TIKeyboardShortcut");
	CHECK(cls != Nil);
	CHECK(cls == [TIKeyboardShortcut class]);

	TIKeyboardShortcut *sc1 = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	CHECK(sc1 != nil);
	CHECK([sc1 isKindOfClass:[TIKeyboardShortcut class]]);
	CHECK([sc1 respondsToSelector:@selector(keyEquivalent)]);
	CHECK([sc1 respondsToSelector:@selector(modifierFlags)]);
	CHECK(![sc1 respondsToSelector:NSSelectorFromString(@"displayString")]);
	CHECK([sc1.keyEquivalent isEqualToString:@"s"]);
	CHECK(sc1.modifierFlags == (1UL << 20));

	NSMutableString *mutKey = [NSMutableString stringWithString:@"s"];
	TIKeyboardShortcut *sc2 = [TIKeyboardShortcut shortcutWithKeyEquivalent:mutKey modifierFlags:(1UL << 20)];
	[mutKey appendString:@"z"];
	CHECK(sc2 != nil);
	CHECK([sc2.keyEquivalent isEqualToString:@"s"]);

	TIKeyboardShortcut *sc3 = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"s" modifierFlags:(1UL << 19)];
	CHECK(sc3 != nil);
	CHECK([sc3.keyEquivalent isEqualToString:@"s"]);
	CHECK(sc3.modifierFlags == (1UL << 19));

	TIKeyboardShortcut *scOtherKey = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"x" modifierFlags:(1UL << 20)];
	CHECK(scOtherKey != nil);

	CHECK([sc1 isEqual:sc1]);
	CHECK([sc1 isEqual:sc2]);
	CHECK([sc2 isEqual:sc1]);
	CHECK([sc1 hash] == [sc2 hash]);
	CHECK(![sc1 isEqual:sc3]);
	CHECK([sc1 hash] != [sc3 hash]);
	CHECK(![sc1 isEqual:scOtherKey]);
	CHECK([sc1 hash] != [scOtherKey hash]);
	CHECK(![sc1 isEqual:nil]);
	CHECK(![sc1 isEqual:@"s"]);

	CHECK(![sc1 conformsToProtocol:@protocol(NSCopying)]);
	TIKeyboardShortcut *cp = [sc1 copy];
	CHECK(cp != nil);
	CHECK([cp isKindOfClass:[TIKeyboardShortcut class]]);
	CHECK([sc1 isEqual:cp]);
	CHECK([cp isEqual:sc1]);
	CHECK([cp.keyEquivalent isEqualToString:@"s"]);
	CHECK(cp.modifierFlags == (1UL << 20));
#if !__has_feature(objc_arc)
	[cp release];
#endif

	TIKeyboardShortcut *nilSc = [TIKeyboardShortcut shortcutWithKeyEquivalent:nil modifierFlags:0];
	CHECK(nilSc != nil);
	CHECK([nilSc respondsToSelector:@selector(keyEquivalent)]);
	CHECK([nilSc respondsToSelector:@selector(modifierFlags)]);
	CHECK(nilSc.keyEquivalent == nil);
	CHECK(nilSc.modifierFlags == 0);
	CHECK([nilSc isEqual:[TIKeyboardShortcut shortcutWithKeyEquivalent:nil modifierFlags:0]]);
	CHECK(![nilSc isEqual:sc1]);
	CHECK(![sc1 isEqual:nilSc]);

	TIKeyboardShortcut *emptySc = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"" modifierFlags:0];
	CHECK(emptySc != nil);
	CHECK(![emptySc isEqual:nilSc]);
	CHECK(![nilSc isEqual:emptySc]);

	TIKeyboardShortcut *initSc = [[TIKeyboardShortcut alloc] initWithKeyEquivalent:@"a" modifierFlags:(1UL << 18)];
	CHECK(initSc != nil);
	CHECK([initSc.keyEquivalent isEqualToString:@"a"]);
	CHECK(initSc.modifierFlags == (1UL << 18));
#if !__has_feature(objc_arc)
	[initSc release];
#endif

	NSDictionary *attrs = [NSDictionary dictionaryWithObject:@"value" forKey:@"key"];

	TIKeyboardShortcut *locNilLayout = [TIKeyboardShortcut localizedKeyboardShortcut:sc1 forKeyboardLayout:nil withAttributes:nil];
	CHECK(locNilLayout != nil);
	CHECK([locNilLayout isKindOfClass:[TIKeyboardShortcut class]]);
	CHECK([locNilLayout.keyEquivalent isEqualToString:@"s"]);
	CHECK(locNilLayout.modifierFlags == (1UL << 20));
	CHECK([locNilLayout isEqual:sc1]);

	TIKeyboardShortcut *locUS = [TIKeyboardShortcut localizedKeyboardShortcut:sc1 forKeyboardLayout:@"US" withAttributes:attrs];
	CHECK(locUS != nil);
	CHECK([locUS isKindOfClass:[TIKeyboardShortcut class]]);
	CHECK([locUS.keyEquivalent isEqualToString:@"s"]);
	CHECK(locUS.modifierFlags == (1UL << 20));
	CHECK([locUS isEqual:sc1]);

	TIKeyboardShortcut *locNilShortcut = [TIKeyboardShortcut localizedKeyboardShortcut:nil forKeyboardLayout:nil withAttributes:nil];
	CHECK(locNilShortcut != nil);
	CHECK([locNilShortcut isKindOfClass:[TIKeyboardShortcut class]]);
	CHECK(locNilShortcut.keyEquivalent == nil);
	CHECK(locNilShortcut.modifierFlags == 0);
	CHECK([locNilShortcut isEqual:nilSc]);

	BOOL invalidLayoutThrew = NO;
	@try {
		NSData *badLayout = [NSData dataWithBytes:"US" length:2];
		(void)[TIKeyboardShortcut localizedKeyboardShortcut:sc1 forKeyboardLayout:(NSString *)badLayout withAttributes:attrs];
	} @catch (NSException *ex) {
		invalidLayoutThrew = [[ex name] isEqualToString:NSInvalidArgumentException];
	}
	CHECK(invalidLayoutThrew);

#if !__has_feature(objc_arc)
	[pool release];
#endif
	printf(failures ? "FAILED (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
