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

#import <AVFAudio/AVAudioEngine.h>
#import <AVFAudio/AVAudioInputNode.h>
#import <AVFAudio/AVAudioOutputNode.h>
#import <AVFAudio/AVAudioMixerNode.h>
#import <AVFAudio/AVAudioEnvironmentNode.h>
#import <AVFAudio/AVAudioSourceNode.h>
#import "AVAudioNodeInternal.h"
#import "AVFAudioStub.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

NSString *const AVAudioEngineConfigurationChangeNotification = @"AVAudioEngineConfigurationChangeNotification";

typedef struct AEConnection {
	AVAudioNode *src;
	AVAudioNodeBus srcBus;
	AVAudioNode *dst;
	AVAudioNodeBus dstBus;
	AVAudioFormat *format;
} AEConnection;

typedef struct AVEngineImpl {
	pthread_mutex_t engineLock;

	AVAudioOutputNode *outputNode;
	AVAudioInputNode *inputNode;
	AVAudioMixerNode *mainMixerNode;
	NSMutableSet<AVAudioNode *> *nodes;
	AEConnection *connections;
	size_t connCount;
	size_t connCap;

	BOOL running;
	double sampleRate;
} AVEngineImpl;

static void AEAttachLocked(AVEngineImpl *impl, AVAudioEngine *engine, AVAudioNode *node)
{
	if (!node)
		return;
	AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(node);
	if (!nImpl)
		return;
	pthread_mutex_lock(&nImpl->lock);
	if (nImpl->engine && nImpl->engine != engine)
	{
		pthread_mutex_unlock(&nImpl->lock);
		return;
	}
	nImpl->engine = engine;
	pthread_mutex_unlock(&nImpl->lock);
	[impl->nodes addObject:node];
}

static AVAudioOutputNode *AEOutputNodeLocked(AVEngineImpl *impl, AVAudioEngine *engine)
{
	if (!impl->outputNode)
	{
		impl->outputNode = [[AVAudioOutputNode alloc] init];
		AEAttachLocked(impl, engine, impl->outputNode);
	}
	return impl->outputNode;
}

static void AERemoveConnectionsMatching(AVEngineImpl *impl, AVAudioNode *node, BOOL checkSrc, BOOL checkDst,
	BOOL matchBus, AVAudioNodeBus bus)
{
	size_t writeIdx = 0;
	for (size_t i = 0; i < impl->connCount; i++)
	{
		AEConnection *c = &impl->connections[i];
		const BOOL hitSrc = checkSrc && c->src == node && (!matchBus || c->srcBus == bus);
		const BOOL hitDst = checkDst && c->dst == node && (!matchBus || c->dstBus == bus);
		if (hitSrc || hitDst)
		{
			[c->src release];
			[c->dst release];
			[c->format release];
		}
		else
		{
			if (writeIdx != i)
				impl->connections[writeIdx] = *c;
			writeIdx++;
		}
	}
	impl->connCount = writeIdx;
}

static void AEDisconnect(AVEngineImpl *impl, AVAudioNode *node, BOOL isInput, BOOL matchBus, AVAudioNodeBus bus)
{
	if (!node)
		return;
	pthread_mutex_lock(&impl->engineLock);
	AERemoveConnectionsMatching(impl, node, !isInput, isInput, matchBus, bus);
	pthread_mutex_unlock(&impl->engineLock);
}

static void AEConnectLocked(AVEngineImpl *impl, AVAudioEngine *engine, AVAudioNode *node1, AVAudioNode *node2,
	AVAudioNodeBus bus1, AVAudioNodeBus bus2, AVAudioFormat *format, BOOL replaceSourceBus)
{
	if (!node1 || !node2)
		return;
	if (![impl->nodes containsObject:node1] || ![impl->nodes containsObject:node2])
		return;

	AVAudioFormat *resolved = format ? format : [node1 outputFormatForBus:bus1];
	if (!resolved)
		resolved = [node2 inputFormatForBus:bus2];
	if (!resolved)
		resolved = [AEOutputNodeLocked(impl, engine) outputFormatForBus:0];

	if (replaceSourceBus)
		AERemoveConnectionsMatching(impl, node1, YES, NO, YES, bus1);
	AERemoveConnectionsMatching(impl, node2, NO, YES, YES, bus2);

	if (impl->connCount == impl->connCap)
	{
		const size_t nextCap = impl->connCap ? impl->connCap * 2 : 8;
		AEConnection *grown = realloc(impl->connections, nextCap * sizeof(AEConnection));
		if (!grown)
			return;
		impl->connections = grown;
		impl->connCap = nextCap;
	}
	impl->connections[impl->connCount++] = (AEConnection){
		.src = [node1 retain],
		.srcBus = bus1,
		.dst = [node2 retain],
		.dstBus = bus2,
		.format = [resolved retain],
	};

	if (resolved)
	{
		if (![node1 isKindOfClass:[AVAudioSourceNode class]] || ![node1 outputFormatForBus:bus1])
			AVAudioNodeSetFormat(node1, NO, bus1, resolved);
		AVAudioNodeSetFormat(node2, YES, bus2, resolved);
	}
	AVAudioNodeImpl *dstImpl = AVAudioNodeGetImpl(node2);
	if (dstImpl)
	{
		pthread_mutex_lock(&dstImpl->lock);
		if (bus2 >= dstImpl->nextInputBus)
			dstImpl->nextInputBus = bus2 + 1;
		pthread_mutex_unlock(&dstImpl->lock);
	}
}

@implementation AVAudioEngine

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	AVEngineImpl *impl = calloc(1, sizeof(AVEngineImpl));
	if (!impl)
	{
		[self release];
		return nil;
	}
	pthread_mutex_init(&impl->engineLock, NULL);
	impl->nodes = [[NSMutableSet alloc] init];
	impl->sampleRate = 48000.0;
	_impl = impl;
	return self;
}

- (void)dealloc
{
	[self stop];
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	_impl = NULL;
	if (impl)
	{
		pthread_mutex_lock(&impl->engineLock);
		for (AVAudioNode *n in impl->nodes)
		{
			AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(n);
			if (nImpl)
			{
				pthread_mutex_lock(&nImpl->lock);
				nImpl->engine = nil;
				pthread_mutex_unlock(&nImpl->lock);
			}
		}
		for (size_t i = 0; i < impl->connCount; i++)
		{
			[impl->connections[i].src release];
			[impl->connections[i].dst release];
			[impl->connections[i].format release];
		}
		free(impl->connections);
		[impl->nodes release];
		[impl->mainMixerNode release];
		[impl->inputNode release];
		[impl->outputNode release];
		pthread_mutex_unlock(&impl->engineLock);
		pthread_mutex_destroy(&impl->engineLock);
		free(impl);
	}
	[super dealloc];
}

- (AVAudioOutputNode *)outputNode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AVAudioOutputNode *node = AEOutputNodeLocked(impl, self);
	pthread_mutex_unlock(&impl->engineLock);
	return node;
}

- (AVAudioInputNode *)inputNode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	if (!impl->inputNode)
	{
		impl->inputNode = [[AVAudioInputNode alloc] init];
		AEAttachLocked(impl, self, impl->inputNode);
	}
	AVAudioInputNode *node = impl->inputNode;
	pthread_mutex_unlock(&impl->engineLock);
	return node;
}

- (AVAudioMixerNode *)mainMixerNode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	if (!impl->mainMixerNode)
	{
		impl->mainMixerNode = [[AVAudioMixerNode alloc] init];
		AEAttachLocked(impl, self, impl->mainMixerNode);
		AVAudioOutputNode *outNode = AEOutputNodeLocked(impl, self);
		AEConnectLocked(impl, self, impl->mainMixerNode, outNode, 0, 0, nil, YES);
	}
	AVAudioMixerNode *node = impl->mainMixerNode;
	pthread_mutex_unlock(&impl->engineLock);
	return node;
}

- (BOOL)isRunning
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	BOOL running = impl->running;
	pthread_mutex_unlock(&impl->engineLock);
	return running;
}

- (NSSet<AVAudioNode *> *)attachedNodes
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	NSSet *copy = [[impl->nodes copy] autorelease];
	pthread_mutex_unlock(&impl->engineLock);
	return copy;
}

- (void)attachNode:(AVAudioNode *)node
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AEAttachLocked(impl, self, node);
	pthread_mutex_unlock(&impl->engineLock);
}

- (void)detachNode:(AVAudioNode *)node
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	if (!node)
		return;
	pthread_mutex_lock(&impl->engineLock);
	if (node == impl->outputNode || node == impl->inputNode || node == impl->mainMixerNode)
	{
		pthread_mutex_unlock(&impl->engineLock);
		return;
	}
	if ([impl->nodes containsObject:node])
	{
		AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(node);
		if (nImpl)
		{
			pthread_mutex_lock(&nImpl->lock);
			nImpl->engine = nil;
			pthread_mutex_unlock(&nImpl->lock);
		}
		AERemoveConnectionsMatching(impl, node, YES, YES, NO, 0);
		[impl->nodes removeObject:node];
	}
	pthread_mutex_unlock(&impl->engineLock);
}

- (void)connect:(AVAudioNode *)node1 to:(AVAudioNode *)node2 format:(AVAudioFormat *)format
{
	[self connect:node1 to:node2 fromBus:0 toBus:0 format:format];
}

- (void)connect:(AVAudioNode *)node1 to:(AVAudioNode *)node2 fromBus:(AVAudioNodeBus)bus1 toBus:(AVAudioNodeBus)bus2 format:(AVAudioFormat *)format
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AEConnectLocked(impl, self, node1, node2, bus1, bus2, format, YES);
	pthread_mutex_unlock(&impl->engineLock);
}

- (void)disconnectNodeInput:(AVAudioNode *)node
{
	AEDisconnect((AVEngineImpl *)_impl, node, YES, NO, 0);
}

- (void)disconnectNodeInput:(AVAudioNode *)node bus:(AVAudioNodeBus)bus
{
	AEDisconnect((AVEngineImpl *)_impl, node, YES, YES, bus);
}

- (void)disconnectNodeOutput:(AVAudioNode *)node
{
	AEDisconnect((AVEngineImpl *)_impl, node, NO, NO, 0);
}

- (void)disconnectNodeOutput:(AVAudioNode *)node bus:(AVAudioNodeBus)bus
{
	AEDisconnect((AVEngineImpl *)_impl, node, NO, YES, bus);
}

- (void)prepare
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AVAudioOutputNode *outNode = AEOutputNodeLocked(impl, self);
	impl->sampleRate = AVAudioOutputNodeSampleRate(outNode);
	pthread_mutex_unlock(&impl->engineLock);
}

- (BOOL)startAndReturnError:(NSError **)outError
{
	if (outError)
		*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:-1 userInfo:nil];
	return NO;
}

- (void)pause
{
}

- (void)stop
{
}

- (void)reset
{
	[self stop];
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	for (AVAudioNode *n in impl->nodes)
		[n reset];
	pthread_mutex_unlock(&impl->engineLock);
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
