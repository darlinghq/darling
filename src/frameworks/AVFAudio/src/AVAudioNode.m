/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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

#import <AVFAudio/AVAudioNode.h>
#import <AVFAudio/AVAudioChannelLayout.h>
#import "AVAudioNodeInternal.h"
#import "AVFAudioStub.h"
#include <Block.h>
#include <stdlib.h>

AVAudioNodeImpl *AVAudioNodeGetImpl(AVAudioNode *node)
{
	return node ? (AVAudioNodeImpl *)[node _nodeImpl] : NULL;
}

AVAudioFormat *AVAudioDefaultStereoFormat(double sampleRate)
{
	AVAudioChannelLayout *layout = [AVAudioChannelLayout layoutWithLayoutTag:kAudioChannelLayoutTag_Stereo];
	return [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32
		sampleRate:(sampleRate > 0 ? sampleRate : 48000.0)
		interleaved:NO
		channelLayout:layout] autorelease];
}

void AVAudioNodeSetFormat(AVAudioNode *node, BOOL isInput, AVAudioNodeBus bus, AVAudioFormat *format)
{
	AVAudioNodeImpl *impl = AVAudioNodeGetImpl(node);
	if (!impl)
		return;
	pthread_mutex_lock(&impl->lock);
	NSMutableDictionary *dict = isInput ? impl->inputFormats : impl->outputFormats;
	if (format)
		[dict setObject:format forKey:@(bus)];
	else
		[dict removeObjectForKey:@(bus)];
	pthread_mutex_unlock(&impl->lock);
}

@implementation AVAudioNode

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	AVAudioNodeImpl *impl = calloc(1, sizeof(AVAudioNodeImpl));
	if (!impl)
	{
		[self release];
		return nil;
	}
	pthread_mutex_init(&impl->lock, NULL);
	atomic_init(&impl->volume, 1.0f);
	atomic_init(&impl->pan, 0.0f);
	impl->inputFormats = [[NSMutableDictionary alloc] init];
	impl->outputFormats = [[NSMutableDictionary alloc] init];
	_impl = impl;
	return self;
}

- (void *)_nodeImpl
{
	return _impl;
}

- (void)dealloc
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	_impl = NULL;
	if (impl)
	{
		if (impl->audioUnit)
		{
			AudioUnitUninitialize(impl->audioUnit);
			AudioComponentInstanceDispose(impl->audioUnit);
			impl->audioUnit = NULL;
		}
		if (impl->renderBlock)
		{
			Block_release(impl->renderBlock);
			impl->renderBlock = nil;
		}
		if (impl->receiverBlock)
			Block_release(impl->receiverBlock);
		[impl->blockFormat release];
		[impl->inputFormats release];
		[impl->outputFormats release];
		objc_destroyWeak(&impl->weakEngine);
		pthread_mutex_destroy(&impl->lock);
		free(impl);
	}
	[super dealloc];
}

- (AVAudioEngine *)engine
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (!impl)
		return nil;
	pthread_mutex_lock(&impl->lock);
	AVAudioEngine *engine = impl->engine;
	pthread_mutex_unlock(&impl->lock);
	return engine;
}

- (NSUInteger)numberOfInputs
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (!impl)
		return 0;
	pthread_mutex_lock(&impl->lock);
	NSUInteger count = [impl->inputFormats count];
	pthread_mutex_unlock(&impl->lock);
	return count;
}

- (NSUInteger)numberOfOutputs
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (!impl)
		return 0;
	pthread_mutex_lock(&impl->lock);
	NSUInteger count = [impl->outputFormats count];
	pthread_mutex_unlock(&impl->lock);
	return count;
}

- (float)volume
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	return impl ? atomic_load_explicit(&impl->volume, memory_order_relaxed) : 0.0f;
}

- (void)setVolume:(float)volume
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (impl)
	{
		float clamped = !(volume >= 0.0f) ? 0.0f : volume;
		atomic_store_explicit(&impl->volume, clamped, memory_order_relaxed);
	}
}

- (float)pan
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	return impl ? atomic_load_explicit(&impl->pan, memory_order_relaxed) : 0.0f;
}

- (void)setPan:(float)pan
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (impl)
	{
		float clamped = pan < -1.0f ? -1.0f : (pan > 1.0f ? 1.0f : pan);
		atomic_store_explicit(&impl->pan, clamped, memory_order_relaxed);
	}
}

- (AVAudioFormat *)outputFormatForBus:(AVAudioNodeBus)bus
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (!impl)
		return AVAudioDefaultStereoFormat(44100.0);
	pthread_mutex_lock(&impl->lock);
	AVAudioFormat *fmt = [[impl->outputFormats objectForKey:@(bus)] retain];
	pthread_mutex_unlock(&impl->lock);
	return fmt ? [fmt autorelease] : AVAudioDefaultStereoFormat(44100.0);
}

- (AVAudioFormat *)inputFormatForBus:(AVAudioNodeBus)bus
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (!impl)
		return AVAudioDefaultStereoFormat(44100.0);
	pthread_mutex_lock(&impl->lock);
	AVAudioFormat *fmt = [[impl->inputFormats objectForKey:@(bus)] retain];
	pthread_mutex_unlock(&impl->lock);
	return fmt ? [fmt autorelease] : AVAudioDefaultStereoFormat(44100.0);
}

- (void)installTapOnBus:(AVAudioNodeBus)bus bufferSize:(AVAudioFrameCount)bufferSize format:(AVAudioFormat *)format block:(AVAudioNodeTapBlock)tapBlock
{
	// Not implemented: the block is never called.
	NSLog(@"AVFAudio: taps are not implemented for %@", [self class]);
}

- (void)removeTapOnBus:(AVAudioNodeBus)bus
{
	(void)bus;
}

- (void)reset
{
	AVAudioNodeImpl *impl = (AVAudioNodeImpl *)_impl;
	if (!impl)
		return;
	pthread_mutex_lock(&impl->lock);
	impl->sampleTime = 0;
	pthread_mutex_unlock(&impl->lock);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return AVAudioStubSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	NSLog(@"Stub called: %@ in %@", NSStringFromSelector([anInvocation selector]), [self class]);
}

@end
