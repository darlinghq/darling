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

#import <AVFoundation/AVCaptureSession.h>
#import "camera/DarlingCameraBackend.h"
#import "screen/DarlingScreenCaptureBackend.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

#import "audio/DarlingAudioCapture.h"
#import <AVFoundation/AVError.h>

__attribute__((visibility("hidden")))
@interface DarlingCaptureSessionState : NSObject
{
@public
	NSMutableArray *inputs;
	NSMutableArray *outputs;
	NSMutableArray *connections;
	NSMutableDictionary *engines;
	AVCaptureSessionPreset sessionPreset;
	id disconnectObserver;
	NSUInteger configurationDepth;
	BOOL running;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingCaptureSessionState);

@implementation DarlingCaptureSessionState

- (void)dealloc
{
	[inputs release];
	[outputs release];
	[connections release];
	[engines release];
	[sessionPreset release];
	[disconnectObserver release];
	[super dealloc];
}

@end

static char sessionStateKey, weakSessionKey;
#define STATE(session) ((DarlingCaptureSessionState *)objc_getAssociatedObject(session, &sessionStateKey))

static NSValue *engineKey(AVCaptureConnection *connection)
{
	return [NSValue valueWithPointer: connection];
}

@interface AVCaptureSession ()
- (void)darling_microphoneDisconnected:(AVCaptureDevice *)device;
@end

@implementation AVCaptureSession

- (instancetype)init
{
	self = [super init];
	if (self)
	{
		DarlingCaptureSessionState *state = [[DarlingCaptureSessionState alloc] init];
		objc_setAssociatedObject(self, &sessionStateKey, state, OBJC_ASSOCIATION_RETAIN);
		state->inputs = [[NSMutableArray alloc] init];
		state->outputs = [[NSMutableArray alloc] init];
		state->connections = [[NSMutableArray alloc] init];
		state->engines = [[NSMutableDictionary alloc] init];
		state->sessionPreset = [AVCaptureSessionPresetHigh copy];

		NSObject *observation = [[[NSObject alloc] init] autorelease];
		DarlingCaptureSetWeakLink(observation, &weakSessionKey, self);
		state->disconnectObserver = [[[NSNotificationCenter defaultCenter]
			addObserverForName: AVCaptureDeviceWasDisconnectedNotification object: nil queue: nil
			usingBlock: ^(NSNotification *notification) {
				[DarlingCaptureWeakLink(observation, &weakSessionKey) darling_microphoneDisconnected: notification.object];
			}] retain];
		[state release];
	}
	return self;
}

- (void)darling_stopEngineForConnection:(AVCaptureConnection *)connection
{
	DarlingCaptureSessionState *state = STATE(self);
	id engine = [state->engines objectForKey: engineKey(connection)];
	[connection darling_setActive: NO];
	[engine stop];
	[state->engines removeObjectForKey: engineKey(connection)];
}

- (void)darling_detachConnection:(AVCaptureConnection *)connection
{
	[self darling_stopEngineForConnection: connection];
	[[connection output] darling_removeConnection: connection];
	[connection darling_setSession: nil];
	[STATE(self)->connections removeObjectIdenticalTo: connection];
}

- (void)dealloc
{
	DarlingCaptureSessionState *state = STATE(self);
	if (state)
	{
		if (state->disconnectObserver)
			[[NSNotificationCenter defaultCenter] removeObserver: state->disconnectObserver];
		NSArray *connections = [state->connections copy];
		for (AVCaptureConnection *connection in connections)
			[self darling_detachConnection: connection];
		[connections release];
	}
	[super dealloc];
}

- (NSArray<AVCaptureInput *> *)inputs
{
	@synchronized (self) { return [[STATE(self)->inputs copy] autorelease]; }
}

- (NSArray<AVCaptureOutput *> *)outputs
{
	@synchronized (self) { return [[STATE(self)->outputs copy] autorelease]; }
}

- (NSArray<AVCaptureConnection *> *)connections
{
	@synchronized (self) { return [[STATE(self)->connections copy] autorelease]; }
}

- (BOOL)isRunning
{
	@synchronized (self) { return STATE(self)->running; }
}

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
	return [key isEqualToString: @"running"] ? NO : [super automaticallyNotifiesObserversForKey: key];
}

- (AVCaptureSessionPreset)sessionPreset
{
	@synchronized (self) { return [[STATE(self)->sessionPreset retain] autorelease]; }
}

- (void)setSessionPreset:(AVCaptureSessionPreset)sessionPreset
{
	@synchronized (self)
	{
		DarlingCaptureSessionState *state = STATE(self);
		if (!sessionPreset || state->running)
			return;
		AVCaptureSessionPreset copy = [sessionPreset copy];
		[state->sessionPreset release];
		state->sessionPreset = copy;
		// From here on the preset decides about the format, unless the client picks one again.
		for (AVCaptureInput *input in state->inputs)
			if ([input isKindOfClass: [AVCaptureDeviceInput class]])
				[[(AVCaptureDeviceInput *)input device] darling_forgetChosenFormat];
	}
}

- (BOOL)canAddInput:(AVCaptureInput *)input
{
	@synchronized (self)
	{
		if (!input || [STATE(self)->inputs containsObject: input])
			return NO;
		if (![input isKindOfClass: [AVCaptureDeviceInput class]])
			return YES;
		AVCaptureDevice *device = [(AVCaptureDeviceInput *)input device];
		if (![device isConnected])
			return NO;
		for (AVCaptureInput *existing in STATE(self)->inputs)
		{
			if (![existing isKindOfClass: [AVCaptureDeviceInput class]])
				continue;
			AVCaptureDevice *other = [(AVCaptureDeviceInput *)existing device];
			if (device == other || ([device hasMediaType: AVMediaTypeVideo] && [other hasMediaType: AVMediaTypeVideo]))
				return NO;
		}
		return YES;
	}
}

- (BOOL)canAddOutput:(AVCaptureOutput *)output
{
	@synchronized (self)
	{
		return output && ![STATE(self)->outputs containsObject: output];
	}
}

- (AVCaptureDeviceFormat *)darling_cameraFormatForDevice:(AVCaptureDevice *)device
{
	AVCaptureDeviceFormat *format = [device darling_hasChosenFormat]
		? [device activeFormat] : [device darling_formatForPreset: STATE(self)->sessionPreset];
	for (AVCaptureOutput *output in STATE(self)->outputs)
	{
		if ([output isKindOfClass: [AVCaptureVideoDataOutput class]])
		{
			AVCaptureDeviceFormat *requested = [device
				darling_formatForVideoSettings: [(AVCaptureVideoDataOutput *)output videoSettings]];
			if (requested)
			{
				format = requested;
				break;
			}
		}
	}
	return format ?: [device activeFormat];
}

- (AVError)darling_startEngineForConnection:(AVCaptureConnection *)connection
{
	DarlingCaptureSessionState *state = STATE(self);
	if ([state->engines objectForKey: engineKey(connection)])
		return 0;

	AVCaptureInputPort *port = [[connection inputPorts] firstObject];
	AVCaptureInput *input = [port input];
	AVCaptureDevice *device = [input isKindOfClass: [AVCaptureDeviceInput class]]
		? [(AVCaptureDeviceInput *)input device] : nil;
	AVCaptureVideoDataOutput *output = (AVCaptureVideoDataOutput *)[connection output];
	id engine = nil;

	if ([[port mediaType] isEqualToString: AVMediaTypeAudio])
	{
		DarlingAudioCaptureEngine *audioEngine = [[DarlingAudioCaptureEngine alloc]
			initWithDevice: device connection: connection];
		if (![audioEngine start])
		{
			[audioEngine release];
			return [device isConnected] ? AVErrorUnknown : AVErrorDeviceNotConnected;
		}
		engine = audioEngine;
	}
	else if ([input isKindOfClass: [AVCaptureScreenInput class]])
	{
		DarlingScreenCaptureEngine *screenEngine = [[DarlingScreenCaptureEngine alloc]
			initWithOutput: output connection: connection
			videoSettings: [output videoSettings] alwaysDiscardsLateVideoFrames: [output isAlwaysDiscardsLateVideoFrames]
			screenInput: (AVCaptureScreenInput *)input];
		[screenEngine start];
		engine = screenEngine;
	}
	else if (device)
	{
		AVCaptureDeviceFormat *format = [self darling_cameraFormatForDevice: device];
		if (format)
		{
			[device darling_activateFormat: format];
			DarlingCameraCaptureEngine *cameraEngine = [[DarlingCameraCaptureEngine alloc]
				initWithOutput: output connection: connection
				delegate: [output sampleBufferDelegate] queue: [output sampleBufferDelegateQueue]
				format: format videoSettings: [output videoSettings]
				alwaysDiscardsLateVideoFrames: [output isAlwaysDiscardsLateVideoFrames]];
#if defined(HAVE_PIPEWIRE) && HAVE_PIPEWIRE
			[cameraEngine setDevice: device];
#endif
			[cameraEngine start];
			engine = cameraEngine;
		}
	}
	if (engine)
	{
		[state->engines setObject: engine forKey: engineKey(connection)];
		[connection darling_setActive: YES];
		[engine release];
	}
	return 0;
}

- (AVError)darling_startEngines
{
	AVError result = 0;
	for (AVCaptureConnection *connection in STATE(self)->connections)
	{
		AVError error = [self darling_startEngineForConnection: connection];
		if (error)
			result = error;
	}
	return result;
}

- (void)darling_postRuntimeError:(AVError)code
{
	NSError *error = [NSError errorWithDomain: AVFoundationErrorDomain code: code userInfo: nil];
	[[NSNotificationCenter defaultCenter] postNotificationName: AVCaptureSessionRuntimeErrorNotification object: self
		userInfo: [NSDictionary dictionaryWithObject: error forKey: AVCaptureSessionErrorKey]];
}

- (void)darling_updateConnections
{
	DarlingCaptureSessionState *state = STATE(self);
	if (state->configurationDepth)
		return;

	AVCaptureInputPort *videoPort = nil;
	NSMutableArray *audioPorts = [NSMutableArray array];
	for (AVCaptureInput *input in state->inputs)
		for (AVCaptureInputPort *port in [input ports])
		{
			if ([[port mediaType] isEqualToString: AVMediaTypeAudio])
				[audioPorts addObject: port];
			if ([[port mediaType] isEqualToString: AVMediaTypeVideo] &&
				(!videoPort || ([input isKindOfClass: [AVCaptureScreenInput class]] &&
				![[videoPort input] isKindOfClass: [AVCaptureScreenInput class]])))
				videoPort = port;
		}

	NSMutableArray *wanted = [NSMutableArray array];
	for (AVCaptureOutput *output in state->outputs)
	{
		NSArray *ports = nil;
		if ([output isKindOfClass: [AVCaptureAudioDataOutput class]])
			ports = audioPorts;
		else if (videoPort && [output isKindOfClass: [AVCaptureVideoDataOutput class]])
			ports = [NSArray arrayWithObject: videoPort];
		for (AVCaptureInputPort *port in ports)
		{
			NSArray *inputPorts = [NSArray arrayWithObject: port];
			AVCaptureConnection *match = nil;
			for (AVCaptureConnection *connection in state->connections)
				if ([connection output] == output && [[connection inputPorts] isEqualToArray: inputPorts])
				{
					match = connection;
					break;
				}
			if (!match)
			{
				match = [AVCaptureConnection darling_connectionWithInputPorts: inputPorts output: output];
				[match darling_setSession: self];
				[output darling_addConnection: match];
			}
			[match darling_commitEnabled];
			[wanted addObject: match];
		}
	}

	NSArray *previous = [[state->connections copy] autorelease];
	for (AVCaptureConnection *connection in previous)
		if (![wanted containsObject: connection])
			[self darling_detachConnection: connection];

	[state->connections setArray: wanted];
	if (state->running)
	{
		AVError error = [self darling_startEngines];
		if (error)
			[self darling_postRuntimeError: error];
	}
}

- (void)darling_captureEnabledChanged
{
	@synchronized (self)
	{
		if (!STATE(self)->configurationDepth)
			for (AVCaptureConnection *connection in STATE(self)->connections)
				[connection darling_commitEnabled];
	}
}

- (void)addInput:(AVCaptureInput *)input
{
	@synchronized (self)
	{
		if ([self canAddInput: input])
		{
			[STATE(self)->inputs addObject: input];
			for (AVCaptureInputPort *port in [input ports])
				[port darling_setSession: self];
			[self darling_updateConnections];
		}
	}
}

- (void)addOutput:(AVCaptureOutput *)output
{
	@synchronized (self)
	{
		if ([self canAddOutput: output])
		{
			[STATE(self)->outputs addObject: output];
			[self darling_updateConnections];
		}
	}
}

- (void)removeInput:(AVCaptureInput *)input
{
	@synchronized (self)
	{
		if ([STATE(self)->inputs containsObject: input])
		{
			for (AVCaptureInputPort *port in [input ports])
				[port darling_setSession: nil];
			[STATE(self)->inputs removeObjectIdenticalTo: input];
			[self darling_updateConnections];
		}
	}
}

- (void)removeOutput:(AVCaptureOutput *)output
{
	@synchronized (self)
	{
		[STATE(self)->outputs removeObjectIdenticalTo: output];
		[self darling_updateConnections];
	}
}

- (BOOL)canSetSessionPreset:(AVCaptureSessionPreset)preset { return preset != nil; }

- (void)beginConfiguration
{
	@synchronized (self) { ++STATE(self)->configurationDepth; }
}

- (void)commitConfiguration
{
	@synchronized (self)
	{
		DarlingCaptureSessionState *state = STATE(self);
		if (state->configurationDepth && --state->configurationDepth == 0)
			[self darling_updateConnections];
	}
}

- (void)darling_setRunning:(BOOL)value
{
	[self willChangeValueForKey: @"running"];
	STATE(self)->running = value;
	[self didChangeValueForKey: @"running"];
}

- (void)startRunning
{
	@synchronized (self)
	{
		DarlingCaptureSessionState *state = STATE(self);
		if (state->running || state->configurationDepth)
			return;

		BOOL usableInput = NO;
		for (AVCaptureInput *input in state->inputs)
		{
			if ([input isKindOfClass: [AVCaptureScreenInput class]])
				usableInput = YES;
			else if ([input isKindOfClass: [AVCaptureDeviceInput class]])
			{
				AVCaptureDevice *device = [(AVCaptureDeviceInput *)input device];
				if (![device isConnected])
					continue;
				if ([device hasMediaType: AVMediaTypeAudio])
					usableInput = YES;
				else if ([device hasMediaType: AVMediaTypeVideo])
				{
					AVCaptureDeviceFormat *format = [self darling_cameraFormatForDevice: device];
					if (format)
					{
						[device setActiveFormat: format];
						usableInput = YES;
					}
				}
			}
		}
		// GUESS: keep an empty session idle because there is no source to start.
		if (!usableInput)
			return;

		AVError error = [self darling_startEngines];
		if (!error || state->engines.count)
		{
			[self darling_setRunning: YES];
			[[NSNotificationCenter defaultCenter] postNotificationName: AVCaptureSessionDidStartRunningNotification object: self];
		}
		if (error)
			[self darling_postRuntimeError: error];
	}
}

- (void)stopRunning
{
	@synchronized (self)
	{
		DarlingCaptureSessionState *state = STATE(self);
		for (AVCaptureConnection *connection in state->connections)
			[self darling_stopEngineForConnection: connection];
		if (state->running)
		{
			[self darling_setRunning: NO];
			[[NSNotificationCenter defaultCenter] postNotificationName: AVCaptureSessionDidStopRunningNotification object: self];
		}
	}
}

- (void)darling_microphoneDisconnected:(AVCaptureDevice *)device
{
	if (!DarlingAudioIsDevice(device))
		return;

	@synchronized (self)
	{
		if (!STATE(self)->running)
			return;
		NSMutableArray *inputs = [[STATE(self)->inputs mutableCopy] autorelease];
		for (AVCaptureConnection *connection in STATE(self)->connections)
			for (AVCaptureInputPort *port in [connection inputPorts])
				if ([port input])
					[inputs addObject: [port input]];
		for (AVCaptureInput *input in inputs)
			if ([input isKindOfClass: [AVCaptureDeviceInput class]] && [(AVCaptureDeviceInput *)input device] == device)
			{
				[self stopRunning];
				[self darling_postRuntimeError: AVErrorDeviceWasDisconnected];
				break;
			}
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
