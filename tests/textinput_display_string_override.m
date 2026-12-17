// CFLAGS: -F/System/Library/PrivateFrameworks -framework TextInput -framework Foundation
/*
 * Copyright (C) 2026 Darling Team
 *
 * Black-box contract tests for TIKeyboardShortcut.displayStringOverride
 * matching macOS 26.1 arm64 X56 probe observations.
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

int main(void)
{
#if !__has_feature(objc_arc)
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
#endif

	int saved_stderr = dup(STDERR_FILENO);
	int pipefd[2] = { -1, -1 };
	CHECK(saved_stderr >= 0);
	CHECK(pipe(pipefd) == 0);
	if (saved_stderr >= 0 && pipefd[1] >= 0) {
		fflush(stderr);
		CHECK(dup2(pipefd[1], STDERR_FILENO) >= 0);
		close(pipefd[1]);
		pipefd[1] = -1;
	}

	TIKeyboardShortcut *orig = [TIKeyboardShortcut shortcutWithKeyEquivalent:@"s" modifierFlags:(1UL << 20)];
	CHECK(orig != nil);
	CHECK([orig respondsToSelector:@selector(displayStringOverride)]);
	CHECK([orig respondsToSelector:@selector(setDisplayStringOverride:)]);

	Method getter = class_getInstanceMethod([TIKeyboardShortcut class], @selector(displayStringOverride));
	Method setter = class_getInstanceMethod([TIKeyboardShortcut class], @selector(setDisplayStringOverride:));
	CHECK(getter != NULL);
	CHECK(setter != NULL);
#ifdef __LP64__
	const char *getterTypes = method_getTypeEncoding(getter);
	const char *setterTypes = method_getTypeEncoding(setter);
	CHECK(getterTypes != NULL && strcmp(getterTypes, "@16@0:8") == 0);
	CHECK(setterTypes != NULL && strcmp(setterTypes, "v24@0:8@16") == 0);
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
	CHECK([custom2.displayStringOverride isEqualToString:@"Override"]);
	CHECK([custom2 hash] == baseHash);
	CHECK([custom1 isEqual:custom2]);
	CHECK([custom2 isEqual:custom1]);

	TIKeyboardShortcut *cp = [custom1 copy];
	CHECK(cp != nil);
	CHECK([cp isEqual:custom1]);
	CHECK([cp.displayStringOverride isEqualToString:@"Custom"]);
	cp.displayStringOverride = @"ChangedCopy";
	CHECK([custom1.displayStringOverride isEqualToString:@"Custom"]);
	CHECK([cp.displayStringOverride isEqualToString:@"ChangedCopy"]);
	CHECK([cp isEqual:custom1]);
#if !__has_feature(objc_arc)
	[cp release];
#endif

	custom1.displayStringOverride = nil;
	CHECK(custom1.displayStringOverride == nil);

	NSDictionary *attrs = [NSDictionary dictionaryWithObjectsAndKeys:
		@"Ignored", @"displayStringOverride",
		@"Ignored2", @"NSKeyboardShortcutDisplayStringOverride",
		nil];
	TIKeyboardShortcut *localized = [TIKeyboardShortcut localizedKeyboardShortcut:custom2
	                                                         forKeyboardLayout:@"US"
	                                                            withAttributes:attrs];
	CHECK(localized != nil);
	CHECK(localized.displayStringOverride == nil);
	CHECK([localized isEqual:orig]);

	if (saved_stderr >= 0) {
		fflush(stderr);
		dup2(saved_stderr, STDERR_FILENO);
		close(saved_stderr);
		saved_stderr = -1;
	}
	if (pipefd[0] >= 0) {
		char errbuf[4096];
		size_t total = 0;
		ssize_t n;
		while (total + 1 < sizeof(errbuf) && (n = read(pipefd[0], errbuf + total, sizeof(errbuf) - 1 - total)) > 0) {
			total += (size_t)n;
		}
		errbuf[total] = '\0';
		close(pipefd[0]);
		pipefd[0] = -1;
		CHECK(strstr(errbuf, "Stub called:") == NULL);
	}

#if !__has_feature(objc_arc)
	[pool release];
#endif
	printf(failures ? "FAILED (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
