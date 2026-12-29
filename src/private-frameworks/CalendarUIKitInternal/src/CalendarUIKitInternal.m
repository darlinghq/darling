/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#if __has_feature(objc_arc)
#error "CalendarUIKitInternal.m must be compiled with MRC (-fno-objc-arc)"
#endif

// Stubs: the methods of this class are not known.
DARLING_STUB_CLASS(CUIKIReminderDragProvider)

// GUESS: retains the event store; reminder tracking remains unimplemented.
__attribute__((visibility("default")))
@interface CUIKIPendingReminderTracker : NSObject {
@private
	id _eventStore;
}
@property (nonatomic, readonly, retain) id eventStore;
- (instancetype)initWithEventStore:(id)eventStore;
@end

@implementation CUIKIPendingReminderTracker
@synthesize eventStore = _eventStore;
- (instancetype)initWithEventStore:(id)eventStore
{
	if ((self = [super init])) {
		_eventStore = [eventStore retain];
	}
	return self;
}
- (void)dealloc { [_eventStore release]; [super dealloc]; }
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}
- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}
+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}
@end

// GUESS: stores the initialization arguments; reminder editing remains unimplemented.
__attribute__((visibility("default")))
@interface CUIKIReminderEditor : NSObject {
@private
	id _eventStore;
	id _undoManager;
	id _alertDisplayer;
	id _pendingReminderTracker;
}
@property (nonatomic, readonly, retain) id eventStore;
@property (nonatomic, readonly, retain) id undoManager;
@property (nonatomic, readonly, assign) id alertDisplayer;
@property (nonatomic, readonly, retain) id pendingReminderTracker;
- (instancetype)initWithEventStore:(id)eventStore
                       undoManager:(id)undoManager
                    alertDisplayer:(id)alertDisplayer
            pendingReminderTracker:(id)pendingReminderTracker;
@end

@implementation CUIKIReminderEditor
@synthesize eventStore = _eventStore;
@synthesize undoManager = _undoManager;
@synthesize alertDisplayer = _alertDisplayer;
@synthesize pendingReminderTracker = _pendingReminderTracker;
- (instancetype)initWithEventStore:(id)eventStore
                       undoManager:(id)undoManager
                    alertDisplayer:(id)alertDisplayer
            pendingReminderTracker:(id)pendingReminderTracker
{
	if ((self = [super init])) {
		_eventStore = [eventStore retain];
		_undoManager = [undoManager retain];
		_alertDisplayer = alertDisplayer;
		_pendingReminderTracker = [pendingReminderTracker retain];
	}
	return self;
}
- (void)dealloc
{
	[_eventStore release];
	[_undoManager release];
	[_pendingReminderTracker release];
	[super dealloc];
}
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}
- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}
+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}
@end

// GUESS: the signature is not known. With no arguments and no result, a caller's arguments are ignored.
__attribute__((visibility("default"))) void CUIKITriggerReminderSync(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"CalendarUIKitInternal: there is no reminder sync to start");
	});
}
