// Copyright (C) 2026 Lubos Dolezel
//
// The setjmp based exception handlers of the legacy ABI (32-bit programs built with the NS_DURING macros of Mac OS X
// 10.4 and earlier): the program pushes an NSHandler2 record with _NSAddHandler2, tests _setjmp, pops the record with
// _NSRemoveHandler2 when the protected code ends, and takes the exception that was raised from the record with
// _NSExceptionObjectFromHandler2 when the saved state was jumped to. Linked against Cocoa only, as such a program is.
#import <Foundation/NSArray.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>

#define OLD_DURING { NSHandler2 _localHandler; _NSAddHandler2(&_localHandler); if (!_setjmp(_localHandler._state)) {
#define OLD_HANDLER _NSRemoveHandler2(&_localHandler); } else { NSException *localException = _NSExceptionObjectFromHandler2(&_localHandler);
#define OLD_ENDHANDLER } }

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void raiseNamed(NSString *name)
{
	[NSException raise:name format:@"raised %d", 7];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	{
		volatile int body = 0, handled = 0;
		OLD_DURING
			body = 1;
		OLD_HANDLER
			handled = 1;
		OLD_ENDHANDLER
		expect("without an exception the protected code runs and the handler does not", body == 1 && handled == 0);
	}

	{
		volatile int after = 0;
		volatile id caught = nil;
		OLD_DURING
			raiseNamed(@"OldHandlerTest");
			after = 1;
		OLD_HANDLER
			caught = localException;
		OLD_ENDHANDLER
		expect("a raised exception reaches the handler", caught != nil && after == 0);
		expect("its name", [[(NSException *)caught name] isEqualToString:@"OldHandlerTest"]);
		expect("its reason", [[(NSException *)caught reason] isEqualToString:@"raised 7"]);
	}

	{
		volatile id caught = nil;
		OLD_DURING
			(void)[[NSArray array] objectAtIndex:3];
		OLD_HANDLER
			caught = localException;
		OLD_ENDHANDLER
		expect("an exception raised by Foundation reaches the handler",
			caught != nil && [[(NSException *)caught name] isEqualToString:NSRangeException]);
	}

	{
		volatile int innerCaught = 0;
		volatile id outerCaught = nil;
		OLD_DURING
			OLD_DURING
				raiseNamed(@"Inner");
			OLD_HANDLER
				innerCaught = 1;
				[localException raise];
			OLD_ENDHANDLER
		OLD_HANDLER
			outerCaught = localException;
		OLD_ENDHANDLER
		expect("a handler can raise again to the enclosing handler",
			innerCaught == 1 && [[(NSException *)outerCaught name] isEqualToString:@"Inner"]);
	}

	{
		volatile int outerCaught = 0;
		OLD_DURING
			OLD_DURING
				;
			OLD_HANDLER
			OLD_ENDHANDLER
			raiseNamed(@"AfterInner");
		OLD_HANDLER
			outerCaught = 1;
		OLD_ENDHANDLER
		expect("a handler that was removed no longer catches", outerCaught == 1);
	}

	{
		volatile int viaTry = 0, viaHandler = 0;
		OLD_DURING
			@try {
				raiseNamed(@"InTry");
			}
			@catch (NSException *e) {
				viaTry = 1;
			}
		OLD_HANDLER
			viaHandler = 1;
		OLD_ENDHANDLER
		expect("@try inside a handler catches first", viaTry == 1 && viaHandler == 0);
	}

	{
		volatile int viaTry = 0;
		@try {
			OLD_DURING
				raiseNamed(@"InHandler");
			OLD_HANDLER
				[localException raise];
			OLD_ENDHANDLER
		}
		@catch (NSException *e) {
			viaTry = [[e name] isEqualToString:@"InHandler"];
		}
		expect("a handler raising again reaches the enclosing @try", viaTry == 1);
	}

	[pool release];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
