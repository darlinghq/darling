// CFLAGS: -F/System/Library/PrivateFrameworks -framework TextInput -framework Foundation
/*
 * Copyright (C) 2026 Darling Team
 *
 * Black-box contract tests for TIKeyboardShortcut.displayStringOverride
 * matching black-box observations of macOS 26.7.3: the property is retained
 * (not copied) by its setter, and -copy does not carry the override.
 */
#import <Foundation/Foundation.h>
#import <TextInput/TextInput.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
		failures++; \
	} \
} while (0)

@interface _CanaryString : NSString {
@private
	NSString *_backing;
	int *_deallocCount;
}
- (instancetype)initWithString:(NSString *)backing deallocCount:(int *)deallocCount;
@end

@implementation _CanaryString

- (instancetype)initWithString:(NSString *)backing deallocCount:(int *)deallocCount
{
	self = [super init];
	if (self != nil) {
		_backing = [backing copy];
		_deallocCount = deallocCount;
	}
	return self;
}

- (NSUInteger)length
{
	return [_backing length];
}

- (unichar)characterAtIndex:(NSUInteger)index
{
	return [_backing characterAtIndex:index];
}

- (id)copyWithZone:(NSZone *)zone
{
	(void)zone;
	return [self retain];
}

- (void)dealloc
{
	if (_deallocCount != NULL) {
		(*_deallocCount)++;
	}
	[_backing release];
	[super dealloc];
}

@end

int main(void)
{
#if !__has_feature(objc_arc)
	NSAutoreleasePool *outerPool = [[NSAutoreleasePool alloc] init];
#endif

	int saved_stderr = dup(STDERR_FILENO);
	int pipefd[2] = { -1, -1 };
	CHECK(saved_stderr >= 0);
	if (saved_stderr >= 0) {
		CHECK(pipe(pipefd) == 0);
		if (pipefd[1] >= 0) {
			fflush(stderr);
			CHECK(dup2(pipefd[1], STDERR_FILENO) >= 0);
			close(pipefd[1]);
			pipefd[1] = -1;
		}
	}

#if !__has_feature(objc_arc)
	NSAutoreleasePool *innerPool = [[NSAutoreleasePool alloc] init];
#endif

	TIKeyboardShortcut *orig = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	CHECK(orig != nil);
	CHECK([orig respondsToSelector:@selector(displayStringOverride)]);
	CHECK([orig respondsToSelector:@selector(setDisplayStringOverride:)]);

	Method getter = class_getInstanceMethod([TIKeyboardShortcut class], @selector(displayStringOverride));
	Method setter = class_getInstanceMethod([TIKeyboardShortcut class], @selector(setDisplayStringOverride:));
	CHECK(getter != NULL);
	CHECK(setter != NULL);
	const char *getterTypes = method_getTypeEncoding(getter);
	const char *setterTypes = method_getTypeEncoding(setter);
#ifdef __LP64__
	CHECK(getterTypes != NULL && strcmp(getterTypes, "@16@0:8") == 0);
	CHECK(setterTypes != NULL && strcmp(setterTypes, "v24@0:8@16") == 0);
#else
	CHECK(getterTypes != NULL && strcmp(getterTypes, "@8@0:4") == 0);
	CHECK(setterTypes != NULL && strcmp(setterTypes, "v12@0:4@8") == 0);
#endif

	CHECK(orig.displayStringOverride == nil);
	NSUInteger baseHash = [orig hash];

	TIKeyboardShortcut *custom1 = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	CHECK([orig isEqual:custom1]);
	CHECK([custom1 hash] == baseHash);

	custom1.displayStringOverride = @"Custom";
	CHECK([custom1.displayStringOverride isEqualToString:@"Custom"]);
	CHECK([custom1 hash] == baseHash);
	CHECK([orig isEqual:custom1]);
	CHECK([custom1 isEqual:orig]);

	NSMutableString *mutOverride = [NSMutableString stringWithString:@"Override"];
	TIKeyboardShortcut *custom2 = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	custom2.displayStringOverride = mutOverride;
	[mutOverride appendString:@"Mutated"];
	/* the setter retains the object it is given: the later mutation shows through */
	CHECK(custom2.displayStringOverride == mutOverride);
	CHECK([custom2.displayStringOverride isEqualToString:@"OverrideMutated"]);
	CHECK([custom2 hash] == baseHash);
	CHECK([custom1 isEqual:custom2]);
	CHECK([custom2 isEqual:custom1]);

	TIKeyboardShortcut *cp = [custom1 copy];
	CHECK(cp != nil);
	CHECK([cp isEqual:custom1]);
	/* -copy does not carry the override */
	CHECK(cp.displayStringOverride == nil);
	cp.displayStringOverride = @"ChangedCopy";
	CHECK([custom1.displayStringOverride isEqualToString:@"Custom"]);
	CHECK([cp.displayStringOverride isEqualToString:@"ChangedCopy"]);
	CHECK([cp isEqual:custom1]);
#if !__has_feature(objc_arc)
	[cp release];
#endif

	custom1.displayStringOverride = nil;
	CHECK(custom1.displayStringOverride == nil);

	/* MRC retain/release/dealloc canary coverage: self-assign, overwrite, nil-clear, dealloc, copy (which drops the override) */
	int deallocs1 = 0;
	int deallocs2 = 0;
	int deallocs3 = 0;
	int deallocs4 = 0;

	TIKeyboardShortcut *scOwned = [[TIKeyboardShortcut alloc] initWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	_CanaryString *s1 = [[_CanaryString alloc] initWithString:@"First" deallocCount:&deallocs1];
	scOwned.displayStringOverride = s1;
	[s1 release];
	CHECK(deallocs1 == 0);

	scOwned.displayStringOverride = scOwned.displayStringOverride;
	CHECK(deallocs1 == 0);
	CHECK([scOwned.displayStringOverride isEqualToString:@"First"]);

	_CanaryString *s2 = [[_CanaryString alloc] initWithString:@"Second" deallocCount:&deallocs2];
	scOwned.displayStringOverride = s2;
	[s2 release];
	CHECK(deallocs1 == 1);
	CHECK(deallocs2 == 0);

	scOwned.displayStringOverride = nil;
	CHECK(deallocs2 == 1);

	_CanaryString *s3 = [[_CanaryString alloc] initWithString:@"Third" deallocCount:&deallocs3];
	scOwned.displayStringOverride = s3;
	[s3 release];
	CHECK(deallocs3 == 0);
	[scOwned release];
	CHECK(deallocs3 == 1);

	TIKeyboardShortcut *scCopySrc = [[TIKeyboardShortcut alloc] initWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	_CanaryString *s4 = [[_CanaryString alloc] initWithString:@"Fourth" deallocCount:&deallocs4];
	scCopySrc.displayStringOverride = s4;
	[s4 release];
	TIKeyboardShortcut *scCopyDst = [scCopySrc copy];
	CHECK(scCopyDst != nil);
	CHECK(scCopyDst.displayStringOverride == nil);
	CHECK(deallocs4 == 0);
	[scCopySrc release];
	CHECK(deallocs4 == 1);
	[scCopyDst release];

	/* Matches X56 lines 7-10: localizedKeyboardShortcut on orig (displayStringOverride == nil) */
	NSDictionary *emptyAttrs = [NSDictionary dictionary];
	NSDictionary *keyAttrs = [NSDictionary dictionaryWithObject:@"Other" forKey:@"displayStringOverride"];
	NSDictionary *nsKeyAttrs = [NSDictionary dictionaryWithObject:@"Other" forKey:@"NSKeyboardShortcutDisplayStringOverride"];
	id attrCases[4] = { nil, emptyAttrs, keyAttrs, nsKeyAttrs };
	for (size_t i = 0; i < sizeof(attrCases) / sizeof(attrCases[0]); i++) {
		TIKeyboardShortcut *localized = [TIKeyboardShortcut localizedKeyboardShortcut:orig
		                                                         forKeyboardLayout:@"US"
		                                                            withAttributes:attrCases[i]];
		CHECK(localized != nil);
		CHECK(localized.displayStringOverride == nil);
		CHECK([localized isEqual:orig]);
		CHECK([localized hash] == baseHash);
	}

#if !__has_feature(objc_arc)
	[innerPool release];
#endif

	if (saved_stderr >= 0) {
		fflush(stderr);
		dup2(saved_stderr, STDERR_FILENO);
		close(saved_stderr);
		saved_stderr = -1;
	}
	if (pipefd[0] >= 0) {
		const char needle[] = "Stub called:";
		const size_t needleLen = sizeof(needle) - 1;
		char errbuf[512];
		size_t keep = 0;
		ssize_t n;
		int foundStub = 0;
		while ((n = read(pipefd[0], errbuf + keep, sizeof(errbuf) - 1 - keep)) > 0) {
			size_t total = keep + (size_t)n;
			errbuf[total] = '\0';
			if (strstr(errbuf, needle) != NULL) {
				foundStub = 1;
			}
			if (total >= needleLen - 1) {
				keep = needleLen - 1;
				memmove(errbuf, errbuf + total - keep, keep);
			} else {
				keep = total;
			}
		}
		close(pipefd[0]);
		pipefd[0] = -1;
		CHECK(!foundStub);
	}

#if !__has_feature(objc_arc)
	[outerPool release];
#endif
	printf(failures ? "FAILED (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
