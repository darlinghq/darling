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
#import <AVFoundation/AVAudioSettings.h>
#import "audio/DarlingAudioCapture.h"
#import <darling-stub-forwarding.h>

__attribute__((visibility("hidden")))
@interface DarlingAudioDataOutputState : NSObject {
@public
	id<AVCaptureAudioDataOutputSampleBufferDelegate> delegate;
	dispatch_queue_t delegateQueue;
	NSDictionary *audioSettings;
	NSUInteger generation;
	NSUInteger pending;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingAudioDataOutputState);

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
	DarlingAudioDataOutputState *state = STATE(self);
	return (id<AVCaptureAudioDataOutputSampleBufferDelegate>)objc_loadWeak((id *)&state->delegate);
}

- (dispatch_queue_t)sampleBufferDelegateQueue
{
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state) { return state->delegateQueue; }
}

- (void)setSampleBufferDelegate:(id<AVCaptureAudioDataOutputSampleBufferDelegate>)delegate
	queue:(dispatch_queue_t)queue
{
	if (delegate && !queue)
		[NSException raise: NSInvalidArgumentException format: @"An audio sample buffer delegate requires a queue"];
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state)
	{
		objc_storeWeak((id *)&state->delegate, delegate);
		if (queue)
			dispatch_retain(queue);
		if (state->delegateQueue)
			dispatch_release(state->delegateQueue);
		state->delegateQueue = queue;
		++state->generation;
	}
}

- (dispatch_queue_t)darling_copyDelegateQueue:(NSUInteger *)generation
{
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state)
	{
		dispatch_queue_t queue = state->delegateQueue;
		*generation = state->generation;
		if (queue)
			dispatch_retain(queue);
		return queue;
	}
}

- (id<AVCaptureAudioDataOutputSampleBufferDelegate>)darling_delegateForGeneration:(NSUInteger)generation
{
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state)
	{
		return generation == state->generation ? [self sampleBufferDelegate] : nil;
	}
}

- (BOOL)darling_reserveDelivery
{
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state)
	{
		// Share the limit across connections and stop/start cycles.
		if (state->pending == 4)
			return NO;
		++state->pending;
		return YES;
	}
}

- (void)darling_finishDelivery
{
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state) { --state->pending; }
}

- (NSDictionary<NSString *, id> *)audioSettings
{
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state) { return [[state->audioSettings retain] autorelease]; }
}

- (void)setAudioSettings:(NSDictionary<NSString *, id> *)settings
{
	AudioStreamBasicDescription format;
	if (!DarlingAudioParseSettings(settings, NULL, &format))
		[NSException raise: NSInvalidArgumentException format: @"Unsupported audio capture settings"];
	DarlingAudioDataOutputState *state = STATE(self);
	@synchronized (state)
	{
		NSDictionary *copy = [settings copy];
		[state->audioSettings release];
		state->audioSettings = copy;
	}
}

- (AudioStreamBasicDescription)darling_formatForNative:(const AudioStreamBasicDescription *)native
{
	AudioStreamBasicDescription format = { 0 };
	DarlingAudioParseSettings([self audioSettings], native, &format);
	return format;
}

- (NSDictionary *)recommendedAudioSettingsForAssetWriterWithOutputFileType:(AVFileType)fileType
{
	BOOL pcm = [fileType isEqualToString: AVFileTypeWAVE] || [fileType isEqualToString: AVFileTypeCoreAudioFormat] ||
		[fileType isEqualToString: AVFileTypeAIFF] || [fileType isEqualToString: AVFileTypeAIFC];
	BOOL aac = [fileType isEqualToString: AVFileTypeQuickTimeMovie] || [fileType isEqualToString: AVFileTypeMPEG4] ||
		[fileType isEqualToString: AVFileTypeAppleM4A];
	if (!pcm && !aac)
		return nil;

	AVCaptureInputPort *port = [[[self connectionWithMediaType: AVMediaTypeAudio] inputPorts] firstObject];
	const AudioStreamBasicDescription *native = CMAudioFormatDescriptionGetStreamBasicDescription([port formatDescription]);
	if (!native)
		return nil;

	AudioStreamBasicDescription format = [self darling_formatForNative: native];
	BOOL bigEndian = [fileType isEqualToString: AVFileTypeAIFF] || [fileType isEqualToString: AVFileTypeAIFC];
	if (aac && format.mChannelsPerFrame > 2)
		return nil;

	NSMutableDictionary *settings = [NSMutableDictionary dictionaryWithObjectsAndKeys:
		[NSNumber numberWithUnsignedInt: pcm ? kAudioFormatLinearPCM : kAudioFormatMPEG4AAC], AVFormatIDKey,
		[NSNumber numberWithDouble: format.mSampleRate], AVSampleRateKey,
		[NSNumber numberWithUnsignedInt: format.mChannelsPerFrame], AVNumberOfChannelsKey, nil];
	if (pcm)
	{
		[settings setObject: [NSNumber numberWithInt: 16] forKey: AVLinearPCMBitDepthKey];
		[settings setObject: [NSNumber numberWithBool: NO] forKey: AVLinearPCMIsFloatKey];
		[settings setObject: [NSNumber numberWithBool: bigEndian] forKey: AVLinearPCMIsBigEndianKey];
		[settings setObject: [NSNumber numberWithBool: NO] forKey: AVLinearPCMIsNonInterleaved];
	}
	return settings;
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
