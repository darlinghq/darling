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

#import <AVFoundation/AVCaptureOutput.h>
#import "DarlingCaptureGraph.h"
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>

@implementation AVCaptureOutput

- (NSArray<AVCaptureConnection *> *)connections
{
	return objc_getAssociatedObject(self, &kDarlingCaptureConnectionsKey) ?: [NSArray array];
}

- (AVCaptureConnection *)connectionWithMediaType:(AVMediaType)mediaType
{
	for (AVCaptureConnection *connection in [self connections])
		for (AVCaptureInputPort *port in [connection inputPorts])
			if ([[port mediaType] isEqualToString: mediaType])
				return connection;
	return nil;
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
