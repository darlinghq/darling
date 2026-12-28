/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <AVFoundation/AVCaptureAudioDataOutput.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>

@interface DarlingAudioDataOutputState : NSObject {
@public
	id<AVCaptureAudioDataOutputSampleBufferDelegate> delegate;
	dispatch_queue_t delegateQueue;
	NSDictionary *audioSettings;
}
@end

@implementation DarlingAudioDataOutputState

- (void)dealloc
{
	objc_storeWeak((id *) &delegate, nil);
	if (delegateQueue)
		dispatch_release(delegateQueue);
	[audioSettings release];
	[super dealloc];
}

@end

static char kDarlingAudioDataOutputStateKey;
#define STATE(self_) ((DarlingAudioDataOutputState *)objc_getAssociatedObject(self_, &kDarlingAudioDataOutputStateKey))

@implementation AVCaptureAudioDataOutput

- (instancetype)init
{
	self = [super init];
	if (self)
	{
		DarlingAudioDataOutputState *state = [[DarlingAudioDataOutputState alloc] init];
		objc_setAssociatedObject(self, &kDarlingAudioDataOutputStateKey, state,
			OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[state release];
	}
	return self;
}

- (id<AVCaptureAudioDataOutputSampleBufferDelegate>)sampleBufferDelegate
{
	return (id<AVCaptureAudioDataOutputSampleBufferDelegate>) objc_loadWeak((id *) &STATE(self)->delegate);
}

- (dispatch_queue_t)sampleBufferDelegateQueue
{
	return STATE(self)->delegateQueue;
}

- (void)setSampleBufferDelegate:(id<AVCaptureAudioDataOutputSampleBufferDelegate>)delegate
	queue:(dispatch_queue_t)queue
{
	objc_storeWeak((id *) &STATE(self)->delegate, delegate);
	if (queue != STATE(self)->delegateQueue)
	{
		if (queue)
			dispatch_retain(queue);
		if (STATE(self)->delegateQueue)
			dispatch_release(STATE(self)->delegateQueue);
		STATE(self)->delegateQueue = queue;
	}
}

- (NSDictionary<NSString *, id> *)audioSettings
{
	return STATE(self)->audioSettings;
}

- (void)setAudioSettings:(NSDictionary<NSString *, id> *)settings
{
	if (settings != STATE(self)->audioSettings)
	{
		[STATE(self)->audioSettings release];
		STATE(self)->audioSettings = [settings copy];
	}
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
