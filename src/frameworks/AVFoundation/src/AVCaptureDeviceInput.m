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

#import <AVFoundation/AVCaptureDeviceInput.h>
#import <AVFoundation/AVError.h>
#import "DarlingCaptureGraph.h"
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>

@implementation AVCaptureDeviceInput

+ (instancetype)deviceInputWithDevice:(AVCaptureDevice *)device error:(NSError **)error
{
	return [[[self alloc] initWithDevice: device error: error] autorelease];
}

- (instancetype)initWithDevice:(AVCaptureDevice *)device error:(NSError **)error
{
	if (!device || ![device isConnected])
	{
		if (error)
			*error = [NSError errorWithDomain: AVFoundationErrorDomain code: AVErrorDeviceNotConnected userInfo: nil];
		[self release];
		return nil;
	}
	self = [super init];
	if (self)
	{
		AVMediaType mediaType = [device hasMediaType: AVMediaTypeAudio] ? AVMediaTypeAudio : AVMediaTypeVideo;
		AVCaptureInputPort *port = [AVCaptureInputPort darling_portWithInput: self mediaType: mediaType];
		objc_setAssociatedObject(self, &kDarlingCaptureDeviceInputDeviceKey, device, OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &kDarlingCapturePortsKey, [NSArray arrayWithObject: port], OBJC_ASSOCIATION_RETAIN);
	}
	return self;
}

- (AVCaptureDevice *)device
{
	return objc_getAssociatedObject(self, &kDarlingCaptureDeviceInputDeviceKey);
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
