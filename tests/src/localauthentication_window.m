/*
This file is part of Darling.

Copyright (C) 2027 Lubos Dolezel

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

// What the windows of another process show, for localauthentication-host.py:
// PID prints a line for each window, text and button; PID TITLE presses the button with that title.
#import <ApplicationServices/ApplicationServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>

static id copyAttribute(AXUIElementRef element, CFStringRef name)
{
	CFTypeRef value = NULL;
	if (AXUIElementCopyAttributeValue(element, name, &value) != kAXErrorSuccess)
		return nil;
	return [(id)value autorelease];
}

static BOOL visit(AXUIElementRef element, NSString *press)
{
	NSString *role = copyAttribute(element, CFSTR("AXRole"));
	NSString *title = copyAttribute(element, CFSTR("AXTitle"));
	if ([role isEqualToString:@"AXWindow"] && !press)
		printf("WINDOW %s\n", [title UTF8String]);
	if ([role isEqualToString:@"AXStaticText"] && !press)
		printf("TEXT %s\n", [[copyAttribute(element, CFSTR("AXValue")) description] UTF8String]);
	if ([role isEqualToString:@"AXButton"] && [title length]) {
		if (!press)
			printf("BUTTON %s\n", [title UTF8String]);
		else if ([title isEqualToString:press])
			return AXUIElementPerformAction(element, CFSTR("AXPress")) == kAXErrorSuccess;
	}
	for (id child in (NSArray *)copyAttribute(element, CFSTR("AXChildren"))) {
		if (visit((AXUIElementRef)child, press) && press)
			return YES;
	}
	return NO;
}

int main(int argc, char **argv)
{
	if (argc < 2)
		return 2;
	@autoreleasepool {
		NSString *press = argc > 2 ? [NSString stringWithUTF8String:argv[2]] : nil;
		AXUIElementRef application = AXUIElementCreateApplication(atoi(argv[1]));
		BOOL pressed = NO;
		for (id window in (NSArray *)copyAttribute(application, CFSTR("AXWindows")))
			pressed = pressed || visit((AXUIElementRef)window, press);
		CFRelease(application);
		return press && !pressed ? 1 : 0;
	}
}
