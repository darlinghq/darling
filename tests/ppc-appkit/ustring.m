// Copyright (C) 2026 Lubos Dolezel
//
// A window with text that is not ASCII: labels and a button whose strings come from DARLING_USTR (darling-ustring.h),
// and a label truncated at its tail, which AppKit ends with its own ellipsis constant. Checks that the labels keep the
// characters (the same string and size as the strings made from UTF-8 at run time), prints "READY" once the window is
// shown, stays for the number of seconds of the first argument (default 20) for a screenshot, then prints "PASS" or
// "FAIL". The ppc build (build.sh, <output>-ustring) and an x86_64 build of the same source should look the same:
//   scripts/guest-cc.sh -a x86_64 -o ustring-window -I src/include tests/ppc-appkit/ustring.m -framework AppKit

#import <AppKit/AppKit.h>
#include <stdio.h>
#include <stdlib.h>
#include "darling-ustring.h"

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s %s\n", ok ? "ok" : "FAIL", what);
	fflush(stdout);
	if (!ok)
		failures++;
}

static NSTextField *label(NSView *parent, NSRect frame, NSString *text)
{
	NSTextField *field = [[[NSTextField alloc] initWithFrame:frame] autorelease];
	[field setStringValue:text];
	[field setEditable:NO];
	[field setBezeled:NO];
	[field setDrawsBackground:NO];
	[field setFont:[NSFont systemFontOfSize:16]];
	[parent addSubview:field];
	return field;
}

// The label shows the string the macro made, which must be the string of its UTF-8 spelling, with the same size.
static void expect_label(const char *name, NSTextField *field, const char *utf8)
{
	char what[128];
	NSString *made = [NSString stringWithUTF8String:utf8];
	snprintf(what, sizeof(what), "%s: string", name);
	expect(what, [[field stringValue] isEqualToString:made]);
	NSDictionary *attributes = [NSDictionary dictionaryWithObject:[field font] forKey:NSFontAttributeName];
	NSSize a = [[field stringValue] sizeWithAttributes:attributes];
	NSSize b = [made sizeWithAttributes:attributes];
	snprintf(what, sizeof(what), "%s: size %.1fx%.1f, from UTF-8 %.1fx%.1f", name, a.width, a.height, b.width, b.height);
	expect(what, a.width == b.width && a.height == b.height && a.width > 0);
}

int main(int argc, char **argv)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	int seconds = argc > 1 ? atoi(argv[1]) : 20;
	[NSApplication sharedApplication];

	NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 520, 240)
		styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO];
	[window setTitle:@"ppc ustring"];
	NSView *content = [window contentView];

	NSTextField *quotes = label(content, NSMakeRect(20, 190, 480, 26), DARLING_USTR("Don’t Save — “quoted” café ½"));
	NSTextField *symbols = label(content, NSMakeRect(20, 150, 480, 26), DARLING_USTR("▲ ▼ ◀ ▶ ⇥ ↩ ⌘ ⌥ ⇧ ⌃"));
	NSTextField *truncated = label(content, NSMakeRect(20, 110, 200, 26),
		@"A long label that does not fit in its field");
	[[truncated cell] setLineBreakMode:NSLineBreakByTruncatingTail];
	NSButton *button = [[[NSButton alloc] initWithFrame:NSMakeRect(20, 40, 160, 32)] autorelease];
	[button setTitle:DARLING_USTR("Save…")];
	[button setBezelStyle:NSRoundedBezelStyle];
	[content addSubview:button];

	expect_label("quotes", quotes, "Don\xe2\x80\x99t Save \xe2\x80\x94 \xe2\x80\x9cquoted\xe2\x80\x9d caf\xc3\xa9 \xc2\xbd");
	expect_label("symbols", symbols, "\xe2\x96\xb2 \xe2\x96\xbc \xe2\x97\x80 \xe2\x96\xb6 \xe2\x87\xa5 \xe2\x86\xa9 "
		"\xe2\x8c\x98 \xe2\x8c\xa5 \xe2\x87\xa7 \xe2\x8c\x83");
	expect("button title", [[button title] isEqualToString:[NSString stringWithUTF8String:"Save\xe2\x80\xa6"]]);

	[window center];
	[window makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:2]];
	printf("READY\n");
	fflush(stdout);
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];

	[window close];
	[pool release];
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
