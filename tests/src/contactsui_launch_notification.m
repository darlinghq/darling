// CFLAGS: -framework Foundation -framework ContactsUI -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// The value of a notification name that Contacts imports.
#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString * const CNUIApplicationDidCompletelyFinishLaunching;

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	BOOL ok = [CNUIApplicationDidCompletelyFinishLaunching isEqualToString:@"CNUIApplicationDidCompletelyFinishLaunching"];
	printf("%s\n", ok ? "PASS" : "FAIL");
	[pool release];
	return ok ? 0 : 1;
}
