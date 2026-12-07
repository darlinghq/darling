// Copyright (C) 2026 Lubos Dolezel
//
// Compiled with -fobjc-arc, for nib_outlet_ownership.m: nib owners whose outlet instance
// variables are strong, and ones whose outlet instance variables are explicitly unretained.
#import <Cocoa/Cocoa.h>

@interface StrongOutletOwner : NSObject
{
	NSWindow *_window;
	NSView *_initialKeyView;
	NSView *_firstKeyView;
	NSView *_lastKeyView;
}
@end
@implementation StrongOutletOwner
@end

@interface UnretainedOutletOwner : NSObject
{
	__unsafe_unretained NSWindow *_window;
	__unsafe_unretained NSView *_initialKeyView;
	__unsafe_unretained NSView *_firstKeyView;
	__unsafe_unretained NSView *_lastKeyView;
}
@end
@implementation UnretainedOutletOwner
@end
