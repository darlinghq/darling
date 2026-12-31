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

#import <AVFoundation/AVCaptureInputPort.h>
#import <AVFoundation/AVCaptureDeviceInput.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "DarlingCaptureGraph.h"

const char kDarlingCaptureUniqueIDKey;
const char kDarlingCaptureDeviceTypeKey;
const char kDarlingCaptureNameKey;
const char kDarlingCaptureFormatsKey;
const char kDarlingCaptureActiveFormatKey;
const char kDarlingCapturePortsKey;
const char kDarlingCaptureConnectionsKey;
const char kDarlingCaptureEnabledKey;
const char kDarlingCaptureDeviceInputDeviceKey;
const char kDarlingCaptureMediaTypeKey;

__attribute__((visibility("hidden")))
@interface DarlingCaptureWeakLinkStorage : NSObject
{
@public
	id value;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingCaptureWeakLinkStorage);

@implementation DarlingCaptureWeakLinkStorage
- (void)dealloc
{
	objc_storeWeak(&value, nil);
	[super dealloc];
}
@end

void DarlingCaptureSetWeakLink(id owner, const void *key, id value)
{
	DarlingCaptureWeakLinkStorage *storage = nil;
	if (value)
	{
		storage = [[[DarlingCaptureWeakLinkStorage alloc] init] autorelease];
		objc_storeWeak(&storage->value, value);
	}
	objc_setAssociatedObject(owner, key, storage, OBJC_ASSOCIATION_RETAIN);
}

id DarlingCaptureWeakLink(id owner, const void *key)
{
	DarlingCaptureWeakLinkStorage *storage = objc_getAssociatedObject(owner, key);
	return storage ? objc_loadWeak(&storage->value) : nil;
}

static char portInputKey, portSessionKey, portEnabledKey;

@implementation AVCaptureInputPort

+ (instancetype)darling_portWithInput:(AVCaptureInput *)input mediaType:(AVMediaType)mediaType
{
	AVCaptureInputPort *port = [[[self alloc] init] autorelease];
	DarlingCaptureSetWeakLink(port, &portInputKey, input);
	objc_setAssociatedObject(port, &kDarlingCaptureMediaTypeKey, mediaType, OBJC_ASSOCIATION_RETAIN);
	return port;
}

- (AVCaptureInput *)input { return DarlingCaptureWeakLink(self, &portInputKey); }
- (AVMediaType)mediaType { return [self darling_mediaType]; }

- (CMFormatDescriptionRef)formatDescription
{
	AVCaptureInput *input = [self input];
	if ([input isKindOfClass: [AVCaptureDeviceInput class]])
		return [[[(AVCaptureDeviceInput *)input device] activeFormat] formatDescription];
	return NULL;
}

- (BOOL)isEnabled
{
	NSNumber *value = objc_getAssociatedObject(self, &portEnabledKey);
	return value ? [value boolValue] : YES;
}

- (void)setEnabled:(BOOL)enabled
{
	objc_setAssociatedObject(self, &portEnabledKey, [NSNumber numberWithBool: enabled], OBJC_ASSOCIATION_RETAIN);
	[DarlingCaptureWeakLink(self, &portSessionKey) darling_captureEnabledChanged];
}

- (void)darling_setSession:(AVCaptureSession *)session
{
	DarlingCaptureSetWeakLink(self, &portSessionKey, session);
}

- (AVCaptureDeviceType)sourceDeviceType
{
	AVCaptureInput *input = [self input];
	return [input isKindOfClass: [AVCaptureDeviceInput class]]
		? [[(AVCaptureDeviceInput *)input device] deviceType] : nil;
}

- (AVCaptureDevicePosition)sourceDevicePosition
{
	AVCaptureInput *input = [self input];
	return [input isKindOfClass: [AVCaptureDeviceInput class]]
		? [[(AVCaptureDeviceInput *)input device] position] : AVCaptureDevicePositionUnspecified;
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
