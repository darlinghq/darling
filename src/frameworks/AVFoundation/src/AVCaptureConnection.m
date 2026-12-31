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

#import <AVFoundation/AVCaptureConnection.h>
#import <AVFoundation/AVCaptureAudioChannel.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#import "camera/DarlingCameraBackend.h"
#import "audio/DarlingAudioCapture.h"

static char connectionSessionKey, activeKey, deliveryEnabledKey, audioChannelsKey, audioChannelCountKey;

@implementation AVCaptureConnection

- (BOOL)isEnabled
{
	id value = objc_getAssociatedObject(self, &kDarlingCaptureEnabledKey);
	return value ? [value boolValue] : YES;
}

- (void)setEnabled:(BOOL)enabled
{
	objc_setAssociatedObject(self, &kDarlingCaptureEnabledKey,
		[NSNumber numberWithBool: enabled], OBJC_ASSOCIATION_RETAIN);
	[DarlingCaptureWeakLink(self, &connectionSessionKey) darling_captureEnabledChanged];
}

- (NSArray *)inputPorts
{
	return objc_getAssociatedObject(self, &kDarlingCapturePortsKey) ?: [NSArray array];
}

- (AVCaptureOutput *)output { return [self darling_output]; }
- (BOOL)isActive { return [objc_getAssociatedObject(self, &activeKey) boolValue]; }

- (void)darling_setSession:(AVCaptureSession *)session
{
	DarlingCaptureSetWeakLink(self, &connectionSessionKey, session);
}

- (void)darling_setActive:(BOOL)active
{
	objc_setAssociatedObject(self, &activeKey, [NSNumber numberWithBool: active], OBJC_ASSOCIATION_RETAIN);
}

- (void)darling_commitEnabled
{
	BOOL enabled = [self isEnabled];
	for (AVCaptureInputPort *port in [self inputPorts])
		enabled = enabled && [port isEnabled];
	objc_setAssociatedObject(self, &deliveryEnabledKey, [NSNumber numberWithBool: enabled], OBJC_ASSOCIATION_RETAIN);
}

- (BOOL)darling_deliveryEnabled
{
	return [objc_getAssociatedObject(self, &deliveryEnabledKey) boolValue];
}

- (NSArray *)audioChannels
{
	NSNumber *negotiated = objc_getAssociatedObject(self, &audioChannelCountKey);
	if (negotiated)
		return [self darling_audioChannelsWithCount: [negotiated unsignedIntegerValue]];
	AVCaptureInputPort *port = [[self inputPorts] firstObject];
	if (![[port mediaType] isEqualToString: AVMediaTypeAudio])
		return [NSArray array];
	const AudioStreamBasicDescription *format = CMAudioFormatDescriptionGetStreamBasicDescription([port formatDescription]);
	if (!format)
		return [NSArray array];
	AVCaptureAudioDataOutput *output = (AVCaptureAudioDataOutput *)[self output];
	AudioStreamBasicDescription delivered = output ? [output darling_formatForNative: format] : *format;
	return [self darling_audioChannelsWithCount: delivered.mChannelsPerFrame];
}

- (void)darling_setAudioChannelCount:(NSUInteger)count
{
	objc_setAssociatedObject(self, &audioChannelCountKey,
		count ? [NSNumber numberWithUnsignedInteger: count] : nil, OBJC_ASSOCIATION_RETAIN);
}

- (NSArray *)darling_audioChannelsWithCount:(NSUInteger)count
{
	@synchronized (self)
	{
		NSArray *channels = objc_getAssociatedObject(self, &audioChannelsKey);
		if (!channels || channels.count != count)
		{
			NSMutableArray *updated = [NSMutableArray arrayWithCapacity: count];
			for (NSUInteger index = 0; index < count; ++index)
			{
				AVCaptureAudioChannel *channel = index < channels.count ? [channels objectAtIndex: index]
					: [[[AVCaptureAudioChannel alloc] init] autorelease];
				[updated addObject: channel];
			}
			channels = [[updated copy] autorelease];
			objc_setAssociatedObject(self, &audioChannelsKey, channels, OBJC_ASSOCIATION_RETAIN);
		}
		return channels;
	}
}

- (NSArray<AVCaptureInputPort *> *)videoPorts
{
	NSMutableArray *ports = [NSMutableArray array];
	for (AVCaptureInputPort *port in objc_getAssociatedObject(self, &kDarlingCapturePortsKey))
	{
		if ([[port darling_mediaType] isEqualToString: AVMediaTypeVideo])
			[ports addObject: port];
	}
	return ports;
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
