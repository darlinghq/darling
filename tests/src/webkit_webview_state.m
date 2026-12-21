// CFLAGS: -framework Foundation -framework AppKit -framework WebKit
// Copyright (C) 2026 Lubos Dolezel
//
// The state of a WebView (preferences identifier, preferences, delegates, the drawing flags) lives in
// the instance the program created, on both Objective-C ABIs. On the i386 slice (the legacy ABI) the
// class has to declare its storage in its header, as Apple's does with one private pointer, and a
// subclass that declares instance variables of its own must find them undisturbed.
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

@interface StateSubclass : WebView {
	int _first;
	double _second;
	NSString *_third;
}
- (void)fill;
- (BOOL)filled;
@end

@implementation StateSubclass
- (void)fill {
	_first = 0x1234;
	_second = 2.5;
	_third = [@"third" copy];
}
- (BOOL)filled {
	return _first == 0x1234 && _second == 2.5 && [_third isEqualToString:@"third"];
}
@end

int main(void)
{
	@autoreleasepool {
		WebView *view = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)
		                                       frameName:nil
		                                       groupName:nil];
		CHECK(view != nil);
		CHECK([view drawsBackground] == YES);
		CHECK([view shouldCloseWithWindow] == NO);
		CHECK([view frameLoadDelegate] == nil);

		id delegate = [NSObject new];
		[view setFrameLoadDelegate:delegate];
		[view setPolicyDelegate:delegate];
		[view setUIDelegate:delegate];
		CHECK([view frameLoadDelegate] == delegate);
		CHECK([view policyDelegate] == delegate);
		CHECK([view UIDelegate] == delegate);
		[view setDrawsBackground:NO];
		[view setShouldCloseWithWindow:YES];
		CHECK([view drawsBackground] == NO);
		CHECK([view shouldCloseWithWindow] == YES);

		[view setPreferencesIdentifier:@"org.example.state-test"];
		CHECK([[view preferencesIdentifier] isEqualToString:@"org.example.state-test"]);
		CHECK([view preferences] != nil);
		[view setPreferencesIdentifier:@""];
		CHECK([view preferencesIdentifier] == nil);

		// two views do not share state
		WebView *other = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
		CHECK([other drawsBackground] == YES);
		CHECK([other frameLoadDelegate] == nil);

		StateSubclass *sub = [[StateSubclass alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
		[sub fill];
		[sub setDrawsBackground:NO];
		[sub setFrameLoadDelegate:delegate];
		CHECK([sub filled]);
		CHECK([sub drawsBackground] == NO);
		CHECK([sub frameLoadDelegate] == delegate);
		[view release];
		[other release];
		[sub release];
		[delegate release];
	}
	if (failures)
		return 1;
	printf("PASS: WebView state\n");
	return 0;
}
