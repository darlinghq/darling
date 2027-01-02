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
#import <AVFoundation/AVCaptureVideoPreviewLayer.h>
#import "screen/DarlingScreenCaptureBackend.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

#import "audio/DarlingAudioCapture.h"
#import <AVFoundation/AVError.h>

NSString *const AVCaptureSessionInterruptionSystemPressureStateKey = @"AVCaptureSessionInterruptionSystemPressureStateKey";

__attribute__((visibility("hidden")))
@interface DarlingCaptureSessionState : NSObject
{
@public
	NSMutableArray *inputs;
	NSMutableArray *outputs;
	NSMutableArray *connections;
	NSMutableArray *manualConnections;
	NSMutableSet *manualInputs;
	NSMutableSet *manualOutputs;
	NSMutableDictionary *engines;
	// Keys as in engines, of connections whose engine did not start.
	NSMutableSet *failedConnections;
	// Runtime errors are posted here, one after another.
	dispatch_queue_t errorQueue;
	AVCaptureSessionPreset sessionPreset;
	id disconnectObserver;
	NSUInteger configurationDepth;
	BOOL running;
	BOOL automaticallyConfiguresCaptureDeviceForWideColor;
	BOOL usesApplicationAudioSession;
	BOOL automaticallyConfiguresApplicationAudioSession;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingCaptureSessionState);

@implementation DarlingCaptureSessionState

- (void)dealloc
{
	[inputs release];
	[outputs release];
	[connections release];
	[manualConnections release];
	[manualInputs release];
	[manualOutputs release];
	[engines release];
	[failedConnections release];
	if (errorQueue)
		dispatch_release(errorQueue);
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
- (BOOL)darling_connectionHasEndpoints:(AVCaptureConnection *)connection;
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
		state->manualConnections = [[NSMutableArray alloc] init];
		state->manualInputs = [[NSMutableSet alloc] init];
		state->manualOutputs = [[NSMutableSet alloc] init];
		state->engines = [[NSMutableDictionary alloc] init];
		state->failedConnections = [[NSMutableSet alloc] init];
		state->errorQueue = dispatch_queue_create("AVCaptureSession.errors", DISPATCH_QUEUE_SERIAL);
		state->sessionPreset = [AVCaptureSessionPresetHigh copy];
		state->automaticallyConfiguresCaptureDeviceForWideColor = YES;
		state->usesApplicationAudioSession = YES;
		state->automaticallyConfiguresApplicationAudioSession = YES;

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
	[STATE(self)->failedConnections removeObject: engineKey(connection)];
	[[connection darling_output] darling_removeConnection: connection];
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
	AVCaptureVideoDataOutput *output = (AVCaptureVideoDataOutput *)[connection darling_output];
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
			// A build without a camera backend has no engine.
			AVError error = cameraEngine ? [cameraEngine start] : AVErrorUnknown;
			if (error)
			{
				[cameraEngine release];
				return error;
			}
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
		// A failed start can take long and ask the user again, so only startRunning tries it once more.
		if ([STATE(self)->failedConnections containsObject: engineKey(connection)])
			continue;
		AVError error = [self darling_startEngineForConnection: connection];
		if (error)
		{
			[STATE(self)->failedConnections addObject: engineKey(connection)];
			result = error;
		}
	}
	return result;
}

// GUESS: posted later from another thread, so that a handler which starts the session again neither recurses nor finds
// it locked. The errors of a session come in their order, and never two at once.
- (void)darling_postRuntimeError:(AVError)code
{
	NSError *error = [NSError errorWithDomain: AVFoundationErrorDomain code: code userInfo: nil];
	dispatch_async(STATE(self)->errorQueue, ^{
		[[NSNotificationCenter defaultCenter] postNotificationName: AVCaptureSessionRuntimeErrorNotification object: self
			userInfo: [NSDictionary dictionaryWithObject: error forKey: AVCaptureSessionErrorKey]];
	});
}

- (void)darling_updateConnections
{
	DarlingCaptureSessionState *state = STATE(self);
	if (state->configurationDepth)
		return;

	AVCaptureInputPort *videoPort = nil;
	NSMutableArray *audioPorts = [NSMutableArray array];
	for (AVCaptureInput *input in state->inputs)
	{
		if ([state->manualInputs containsObject: input])
			continue;
		for (AVCaptureInputPort *port in [input ports])
		{
			if ([[port mediaType] isEqualToString: AVMediaTypeAudio])
				[audioPorts addObject: port];
			if ([[port mediaType] isEqualToString: AVMediaTypeVideo] &&
				(!videoPort || ([input isKindOfClass: [AVCaptureScreenInput class]] &&
				![[videoPort input] isKindOfClass: [AVCaptureScreenInput class]])))
				videoPort = port;
		}
	}

	NSMutableArray *wanted = [NSMutableArray array];
	for (AVCaptureConnection *connection in [[state->manualConnections copy] autorelease])
	{
		if (![self darling_connectionHasEndpoints: connection])
		{
			[state->manualConnections removeObjectIdenticalTo: connection];
			continue;
		}
		[connection darling_commitEnabled];
		[wanted addObject: connection];
	}
	for (AVCaptureOutput *output in state->outputs)
	{
		if ([state->manualOutputs containsObject: output])
			continue;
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
				if ([connection darling_output] == output && [[connection inputPorts] isEqualToArray: inputPorts])
				{
					match = connection;
					break;
				}
			if (!match)
			{
				AVCaptureVideoPreviewLayer *layer = [output darling_previewLayer];
				match = layer ? [AVCaptureConnection connectionWithInputPort: port videoPreviewLayer: layer]
					: [AVCaptureConnection connectionWithInputPorts: inputPorts output: output];
				[match darling_setSession: self];
				[output darling_addConnection: match];
			}
			[match darling_commitEnabled];
			if (![wanted containsObject: match])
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

- (BOOL)darling_connectionHasEndpoints:(AVCaptureConnection *)connection
{
	DarlingCaptureSessionState *state = STATE(self);
	NSArray *ports = [connection inputPorts];
	if ([ports count] != 1)
		return NO;
	AVCaptureInputPort *port = [ports firstObject];
	AVCaptureInput *input = [port input];
	if (!input || ![state->inputs containsObject: input] || ![[input ports] containsObject: port])
		return NO;

	AVCaptureVideoPreviewLayer *layer = [connection videoPreviewLayer];
	AVCaptureOutput *output = [connection darling_output];
	if (layer)
		return [layer session] == self && [layer darling_previewOutput] == output &&
			[[port mediaType] isEqualToString: AVMediaTypeVideo];
	if (!output || ![state->outputs containsObject: output])
		return NO;
	if ([[port mediaType] isEqualToString: AVMediaTypeVideo])
		return [output isKindOfClass: [AVCaptureVideoDataOutput class]];
	return [[port mediaType] isEqualToString: AVMediaTypeAudio] &&
		[output isKindOfClass: [AVCaptureAudioDataOutput class]];
}

- (BOOL)canAddConnection:(AVCaptureConnection *)connection
{
	@synchronized (self)
	{
		if (!connection || [connection darling_session] || ![self darling_connectionHasEndpoints: connection])
			return NO;
		for (AVCaptureConnection *existing in STATE(self)->connections)
			if ([existing darling_output] == [connection darling_output] &&
				([connection videoPreviewLayer] || [[existing inputPorts] isEqualToArray: [connection inputPorts]]))
				return NO;
		return YES;
	}
}

- (void)addConnection:(AVCaptureConnection *)connection
{
	@synchronized (self)
	{
		if (![self canAddConnection: connection])
			[NSException raise: NSInvalidArgumentException format: @"The connection cannot be added to this session"];
		DarlingCaptureSessionState *state = STATE(self);
		[state->manualConnections addObject: connection];
		[state->connections addObject: connection];
		[connection darling_setSession: self];
		[[connection darling_output] darling_addConnection: connection];
		[self darling_updateConnections];
	}
}

- (void)removeConnection:(AVCaptureConnection *)connection
{
	@synchronized (self)
	{
		if ([connection darling_session] != self)
			return;
		[STATE(self)->manualConnections removeObjectIdenticalTo: connection];
		[self darling_detachConnection: connection];
	}
}

- (void)darling_addInput:(AVCaptureInput *)input automaticallyConnect:(BOOL)automaticallyConnect
{
	@synchronized (self)
	{
		if ([self canAddInput: input])
		{
			[STATE(self)->inputs addObject: input];
			if (!automaticallyConnect)
				[STATE(self)->manualInputs addObject: input];
			for (AVCaptureInputPort *port in [input ports])
				[port darling_setSession: self];
			[self darling_updateConnections];
		}
	}
}

- (void)addInput:(AVCaptureInput *)input
{
	[self darling_addInput: input automaticallyConnect: YES];
}

- (void)addInputWithNoConnections:(AVCaptureInput *)input
{
	[self darling_addInput: input automaticallyConnect: NO];
}

- (void)darling_addOutput:(AVCaptureOutput *)output automaticallyConnect:(BOOL)automaticallyConnect
{
	@synchronized (self)
	{
		if ([self canAddOutput: output])
		{
			[STATE(self)->outputs addObject: output];
			if (!automaticallyConnect)
				[STATE(self)->manualOutputs addObject: output];
			[self darling_updateConnections];
		}
	}
}

- (void)addOutput:(AVCaptureOutput *)output
{
	[self darling_addOutput: output automaticallyConnect: YES];
}

- (void)addOutputWithNoConnections:(AVCaptureOutput *)output
{
	[self darling_addOutput: output automaticallyConnect: NO];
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
			[STATE(self)->manualInputs removeObject: input];
			[self darling_updateConnections];
		}
	}
}

- (void)removeOutput:(AVCaptureOutput *)output
{
	@synchronized (self)
	{
		[STATE(self)->outputs removeObjectIdenticalTo: output];
		[STATE(self)->manualOutputs removeObject: output];
		[self darling_updateConnections];
	}
}

// Capture operates independently of the audio session and has only sRGB video.
- (BOOL)automaticallyConfiguresCaptureDeviceForWideColor
{
	@synchronized (self) { return STATE(self)->automaticallyConfiguresCaptureDeviceForWideColor; }
}

- (void)setAutomaticallyConfiguresCaptureDeviceForWideColor:(BOOL)enabled
{
	@synchronized (self) { STATE(self)->automaticallyConfiguresCaptureDeviceForWideColor = enabled; }
}

- (BOOL)usesApplicationAudioSession
{
	@synchronized (self) { return STATE(self)->usesApplicationAudioSession; }
}

- (void)setUsesApplicationAudioSession:(BOOL)enabled
{
	@synchronized (self) { STATE(self)->usesApplicationAudioSession = enabled; }
}

- (BOOL)automaticallyConfiguresApplicationAudioSession
{
	@synchronized (self) { return STATE(self)->automaticallyConfiguresApplicationAudioSession; }
}

- (void)setAutomaticallyConfiguresApplicationAudioSession:(BOOL)enabled
{
	@synchronized (self) { STATE(self)->automaticallyConfiguresApplicationAudioSession = enabled; }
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
						[device darling_chooseFormat: format];
						usableInput = YES;
					}
				}
			}
		}
		// GUESS: keep an empty session idle because there is no source to start.
		if (!usableInput)
			return;

		[state->failedConnections removeAllObjects];
		AVError error = [self darling_startEngines];
		// GUESS: a session with audio keeps running when its camera fails.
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
		[state->failedConnections removeAllObjects];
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
