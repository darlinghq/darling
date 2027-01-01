// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import "DarlingAudioCapture.h"
#import "DarlingAudioSamples.h"
#import <AVFoundation/AVAudioSettings.h>
#import <AudioToolbox/AudioConverter.h>
#import <AudioToolbox/AudioUnit.h>
#import <CoreMedia/CoreMedia.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <mach/mach_time.h>
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>

#define AUDIO_SYMBOL(table, handle, name) (table).name = (__typeof__(&(name)))dlsym(handle, #name)
static struct {
	__typeof__(&AudioObjectGetPropertyData) AudioObjectGetPropertyData;
	__typeof__(&AudioObjectGetPropertyDataSize) AudioObjectGetPropertyDataSize;
	__typeof__(&AudioObjectAddPropertyListener) AudioObjectAddPropertyListener;
} hal;

static void loadHAL(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		void *library = dlopen("/System/Library/Frameworks/CoreAudio.framework/CoreAudio", RTLD_LAZY | RTLD_LOCAL);
		if (library)
		{
			AUDIO_SYMBOL(hal, library, AudioObjectGetPropertyData);
			AUDIO_SYMBOL(hal, library, AudioObjectGetPropertyDataSize);
			AUDIO_SYMBOL(hal, library, AudioObjectAddPropertyListener);
		}
	});
}

static BOOL readProperty(AudioObjectID object, AudioObjectPropertySelector selector,
	AudioObjectPropertyScope scope, UInt32 size, void *value)
{
	AudioObjectPropertyAddress address = { selector, scope, kAudioObjectPropertyElementMaster };
	return hal.AudioObjectGetPropertyData &&
		hal.AudioObjectGetPropertyData(object, &address, 0, NULL, &size, value) == noErr;
}

static NSString *deviceString(AudioDeviceID device, AudioObjectPropertySelector selector)
{
	CFStringRef result = NULL;
	if (!readProperty(device, selector, kAudioObjectPropertyScopeGlobal, sizeof(result), &result))
		return nil;
	return [(NSString *)result autorelease];
}

static AudioDeviceID defaultInput(void)
{
	AudioDeviceID device = kAudioObjectUnknown;
	readProperty(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultInputDevice,
		kAudioObjectPropertyScopeGlobal, sizeof(device), &device);
	return device;
}

BOOL DarlingAudioHasDefaultInput(void)
{
	loadHAL();
	return defaultInput() != kAudioObjectUnknown;
}

static void *readArray(AudioObjectID object, AudioObjectPropertyAddress address, UInt32 *size)
{
	if (!hal.AudioObjectGetPropertyDataSize || !hal.AudioObjectGetPropertyData ||
		hal.AudioObjectGetPropertyDataSize(object, &address, 0, NULL, size) != noErr)
	{
		*size = UINT32_MAX;
		return NULL;
	}
	if (!*size)
		return NULL;
	void *data = malloc(*size);
	if (data && hal.AudioObjectGetPropertyData(object, &address, 0, NULL, size, data) != noErr)
	{
		free(data);
		*size = UINT32_MAX;
		return NULL;
	}
	return data;
}

static UInt32 inputChannels(AudioDeviceID device)
{
	AudioObjectPropertyAddress address = {
		kAudioDevicePropertyStreamConfiguration, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster
	};
	UInt32 size = 0, channels = 0;
	AudioBufferList *list = readArray(device, address, &size);
	size_t header = offsetof(AudioBufferList, mBuffers);
	// The driver supplies a variable-length list.
	if (list && size >= header && list->mNumberBuffers <= (size - header) / sizeof(AudioBuffer))
	{
		for (UInt32 i = 0; i < list->mNumberBuffers; ++i)
			channels += list->mBuffers[i].mNumberChannels;
	}
	free(list);
	return channels;
}

__attribute__((visibility("hidden")))
@interface DarlingAudioDeviceState : NSObject
{
@public
	NSString *model;
	NSString *manufacturer;
	int32_t transport;
	_Atomic(AudioDeviceID) deviceID;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingAudioDeviceState);

@implementation DarlingAudioDeviceState
- (void)dealloc
{
	[model release];
	[manufacturer release];
	[super dealloc];
}
@end

__attribute__((visibility("hidden")))
@interface DarlingAudioFormatState : NSObject
{
@public
	CMAudioFormatDescriptionRef description;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingAudioFormatState);

@implementation DarlingAudioFormatState
- (void)dealloc
{
	if (description)
		CFRelease(description);
	[super dealloc];
}
@end

static char deviceKey, formatKey;
static DarlingAudioDeviceState *deviceState(AVCaptureDevice *device)
{
	return objc_getAssociatedObject(device, &deviceKey);
}

BOOL DarlingAudioIsDevice(AVCaptureDevice *device) { return deviceState(device) != nil; }
NSString *DarlingAudioDeviceModel(AVCaptureDevice *device) { return deviceState(device)->model; }
NSString *DarlingAudioDeviceManufacturer(AVCaptureDevice *device) { return deviceState(device)->manufacturer; }
int32_t DarlingAudioDeviceTransport(AVCaptureDevice *device) { return deviceState(device)->transport; }

AudioDeviceID DarlingAudioDeviceID(AVCaptureDevice *device)
{
	DarlingAudioDeviceState *state = deviceState(device);
	return state ? atomic_load(&state->deviceID) : kAudioObjectUnknown;
}

BOOL DarlingAudioDeviceConnected(AVCaptureDevice *device)
{
	AudioDeviceID identifier = DarlingAudioDeviceID(device);
	UInt32 alive = 0;
	return identifier != kAudioObjectUnknown &&
		readProperty(identifier, kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal,
			sizeof(alive), &alive) && alive;
}

CMFormatDescriptionRef DarlingAudioFormatDescription(AVCaptureDeviceFormat *format)
{
	DarlingAudioFormatState *state = objc_getAssociatedObject(format, &formatKey);
	return state ? state->description : NULL;
}

static AudioStreamBasicDescription pcmDescription(DarlingAudioPCM pcm)
{
	AudioFormatFlags flags = kAudioFormatFlagIsPacked;
	flags |= pcm.floating ? kAudioFormatFlagIsFloat : kAudioFormatFlagIsSignedInteger;
	if (pcm.bigEndian)
		flags |= kAudioFormatFlagIsBigEndian;
	if (pcm.planar)
		flags |= kAudioFormatFlagIsNonInterleaved;
	return (AudioStreamBasicDescription) {
		.mSampleRate = pcm.rate, .mFormatID = kAudioFormatLinearPCM, .mFormatFlags = flags,
		.mBytesPerPacket = pcm.bytesPerFrame, .mFramesPerPacket = 1, .mBytesPerFrame = pcm.bytesPerFrame,
		.mChannelsPerFrame = pcm.channels, .mBitsPerChannel = pcm.bits
	};
}

static void updateFormat(AVCaptureDevice *device, UInt32 channels, double rate)
{
	const AudioStreamBasicDescription *old = CMAudioFormatDescriptionGetStreamBasicDescription(
		DarlingAudioFormatDescription([[device formats] firstObject]));
	if (old && old->mChannelsPerFrame == channels && old->mSampleRate == rate)
		return;

	// GUESS: expose native rate and channels as interleaved signed 16-bit PCM.
	DarlingAudioPCM pcm = { .rate = rate, .channels = channels, .bits = 16,
		.bigEndian = kAudioFormatFlagsNativeEndian != 0 };
	if (!DarlingAudioPreparePCM(&pcm))
		return;
	AudioStreamBasicDescription asbd = pcmDescription(pcm);
	CMAudioFormatDescriptionRef description = NULL;
	if (CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &asbd, 0, NULL, 0, NULL, NULL, &description) != noErr)
		return;
	AVCaptureDeviceFormat *format = [[AVCaptureDeviceFormat alloc] init];
	DarlingAudioFormatState *state = [[DarlingAudioFormatState alloc] init];
	state->description = description;
	objc_setAssociatedObject(format, &formatKey, state, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(device, &kDarlingCaptureFormatsKey, [NSArray arrayWithObject: format], OBJC_ASSOCIATION_RETAIN);
	[state release];
	[format release];
}

static AVCaptureDevice *makeDevice(AudioDeviceID identifier, NSString *uid)
{
	AVCaptureDevice *device = [[[AVCaptureDevice alloc] init] autorelease];
	DarlingAudioDeviceState *state = [[DarlingAudioDeviceState alloc] init];
	state->model = [deviceString(identifier, kAudioDevicePropertyModelUID) retain];
	state->manufacturer = [deviceString(identifier, kAudioObjectPropertyManufacturer) retain];
	readProperty(identifier, kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal,
		sizeof(state->transport), &state->transport);
	atomic_init(&state->deviceID, identifier);
	objc_setAssociatedObject(device, &deviceKey, state, OBJC_ASSOCIATION_RETAIN);
	[state release];
	objc_setAssociatedObject(device, &kDarlingCaptureUniqueIDKey, uid, OBJC_ASSOCIATION_RETAIN);
	// GUESS: use the UID as the display name when the driver has no name.
	objc_setAssociatedObject(device, &kDarlingCaptureNameKey,
		deviceString(identifier, kAudioObjectPropertyName) ?: uid, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(device, &kDarlingCaptureDeviceTypeKey, AVCaptureDeviceTypeMicrophone, OBJC_ASSOCIATION_RETAIN);
	return device;
}

static dispatch_queue_t registryQueue, notificationQueue;
static NSMapTable *devicesByUID;
static NSArray *connectedDevices;
static const AudioObjectPropertyAddress deviceListAddress = {
	kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
};

static void refreshDevices(void)
{
	UInt32 size = 0;
	AudioDeviceID *identifiers = readArray(kAudioObjectSystemObject, deviceListAddress, &size);
	if (!identifiers && size != 0)
		return;
	NSMutableArray *found = [NSMutableArray array];
	for (size_t i = 0; identifiers && i < size / sizeof(*identifiers); ++i)
	{
		AudioDeviceID identifier = identifiers[i];
		UInt32 channels = inputChannels(identifier);
		if (!channels)
			continue;
		NSString *uid = deviceString(identifier, kAudioDevicePropertyDeviceUID);
		if (!uid.length)
			continue;
		AVCaptureDevice *device = [devicesByUID objectForKey: uid];
		if (!device)
		{
			device = makeDevice(identifier, uid);
			[devicesByUID setObject: device forKey: uid];
		}
		atomic_store(&deviceState(device)->deviceID, identifier);
		Float64 rate = 0;
		if (!readProperty(identifier, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal,
				sizeof(rate), &rate))
			readProperty(identifier, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeInput,
				sizeof(rate), &rate);
		updateFormat(device, channels, rate);
		[found addObject: device];
	}
	free(identifiers);

	NSMutableArray *removed = [NSMutableArray array];
	NSMutableArray *added = [NSMutableArray array];
	for (AVCaptureDevice *device in connectedDevices)
	{
		if (![found containsObject: device])
		{
			atomic_store(&deviceState(device)->deviceID, kAudioObjectUnknown);
			[removed addObject: device];
		}
	}
	for (AVCaptureDevice *device in found)
	{
		if (connectedDevices && ![connectedDevices containsObject: device])
			[added addObject: device];
	}
	[connectedDevices release];
	connectedDevices = [found copy];

	// Observers may query devices or stop a session.
	if (removed.count || added.count)
		dispatch_async(notificationQueue, ^{
			NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
			for (AVCaptureDevice *device in removed)
				[center postNotificationName: AVCaptureDeviceWasDisconnectedNotification object: device];
			for (AVCaptureDevice *device in added)
				[center postNotificationName: AVCaptureDeviceWasConnectedNotification object: device];
		});
}

static OSStatus deviceListChanged(AudioObjectID object, UInt32 count,
	const AudioObjectPropertyAddress *addresses, void *context)
{
	dispatch_async(registryQueue, ^{ refreshDevices(); });
	return noErr;
}

static void startRegistry(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		loadHAL();
		registryQueue = dispatch_queue_create("org.darlinghq.avfoundation.audio.devices", DISPATCH_QUEUE_SERIAL);
		notificationQueue = dispatch_queue_create("org.darlinghq.avfoundation.audio.notifications", DISPATCH_QUEUE_SERIAL);
		devicesByUID = [[NSMapTable alloc] initWithKeyOptions: NSPointerFunctionsStrongMemory
			valueOptions: NSPointerFunctionsWeakMemory capacity: 0];
		dispatch_sync(registryQueue, ^{
			if (hal.AudioObjectAddPropertyListener)
				hal.AudioObjectAddPropertyListener(kAudioObjectSystemObject, &deviceListAddress, deviceListChanged, NULL);
			refreshDevices();
		});
	});
}

NSArray<AVCaptureDevice *> *DarlingAudioDevices(void)
{
	startRegistry();
	__block NSArray *devices;
	dispatch_sync(registryQueue, ^{
		refreshDevices();
		devices = [connectedDevices retain];
	});
	return [devices autorelease] ?: [NSArray array];
}

AVCaptureDevice *DarlingAudioDefaultDevice(void)
{
	NSArray *devices = DarlingAudioDevices();
	AudioDeviceID identifier = defaultInput();
	if (identifier != kAudioObjectUnknown)
		for (AVCaptureDevice *device in devices)
			if (DarlingAudioDeviceID(device) == identifier)
				return device;
	return nil;
}

BOOL DarlingAudioParseSettings(NSDictionary *settings, const AudioStreamBasicDescription *native,
	AudioStreamBasicDescription *result)
{
	if (settings && ![settings isKindOfClass: [NSDictionary class]])
		return NO;

	NSString *keys[] = { AVFormatIDKey, AVSampleRateKey, AVNumberOfChannelsKey, AVLinearPCMBitDepthKey,
		AVLinearPCMIsFloatKey, AVLinearPCMIsBigEndianKey, AVLinearPCMIsNonInterleaved };
	NSNumber *values[sizeof(keys) / sizeof(*keys)];
	for (NSUInteger index = 0; index < sizeof(keys) / sizeof(*keys); ++index)
	{
		values[index] = [settings objectForKey: keys[index]];
		if (values[index] && ![values[index] isKindOfClass: [NSNumber class]])
			return NO;
	}

	double channels = values[2] ? [values[2] doubleValue] : native ? native->mChannelsPerFrame : 1;
	double bits = values[3] ? [values[3] doubleValue] : 16;
	if ((values[0] && [values[0] doubleValue] != kAudioFormatLinearPCM) ||
		!(channels >= 1 && channels <= DarlingAudioMaxChannels && channels == floor(channels)) ||
		!(bits >= 8 && bits <= 64 && bits == floor(bits)))
		return NO;
	DarlingAudioPCM pcm = {
		.rate = values[1] ? [values[1] doubleValue] : native ? native->mSampleRate : 48000,
		.channels = (UInt32)channels,
		.bits = (UInt32)bits,
		.floating = [values[4] boolValue],
		.bigEndian = values[5] ? [values[5] boolValue] : (kAudioFormatFlagsNativeEndian != 0),
		.planar = [values[6] boolValue],
	};
	if (!DarlingAudioPreparePCM(&pcm))
		return NO;
	*result = pcmDescription(pcm);
	return YES;
}

static DarlingAudioPCM sampleLayout(AudioStreamBasicDescription format)
{
	return (DarlingAudioPCM) {
		.rate = format.mSampleRate, .channels = format.mChannelsPerFrame, .bits = format.mBitsPerChannel,
		.floating = (format.mFormatFlags & kAudioFormatFlagIsFloat) != 0,
		.bigEndian = (format.mFormatFlags & kAudioFormatFlagIsBigEndian) != 0,
		.planar = (format.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0,
		.bytesPerFrame = format.mBytesPerFrame,
	};
}

static struct {
	__typeof__(&AudioComponentFindNext) AudioComponentFindNext;
	__typeof__(&AudioComponentInstanceNew) AudioComponentInstanceNew;
	__typeof__(&AudioComponentInstanceDispose) AudioComponentInstanceDispose;
	__typeof__(&AudioUnitSetProperty) AudioUnitSetProperty;
	__typeof__(&AudioUnitGetProperty) AudioUnitGetProperty;
	__typeof__(&AudioUnitInitialize) AudioUnitInitialize;
	__typeof__(&AudioUnitUninitialize) AudioUnitUninitialize;
	__typeof__(&AudioOutputUnitStart) AudioOutputUnitStart;
	__typeof__(&AudioOutputUnitStop) AudioOutputUnitStop;
	__typeof__(&AudioUnitRender) AudioUnitRender;
	__typeof__(&AudioConverterNew) AudioConverterNew;
	__typeof__(&AudioConverterDispose) AudioConverterDispose;
	__typeof__(&AudioConverterReset) AudioConverterReset;
	__typeof__(&AudioConverterFillComplexBuffer) AudioConverterFillComplexBuffer;
} capture;

static BOOL loadCapture(void)
{
	static dispatch_once_t once;
	static BOOL available;
	dispatch_once(&once, ^{
		void *library = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_LAZY | RTLD_LOCAL);
		if (!library)
			return;
		available =
			(AUDIO_SYMBOL(capture, library, AudioComponentFindNext)) &&
			(AUDIO_SYMBOL(capture, library, AudioComponentInstanceNew)) &&
			(AUDIO_SYMBOL(capture, library, AudioComponentInstanceDispose)) &&
			(AUDIO_SYMBOL(capture, library, AudioUnitSetProperty)) &&
			(AUDIO_SYMBOL(capture, library, AudioUnitGetProperty)) &&
			(AUDIO_SYMBOL(capture, library, AudioUnitInitialize)) &&
			(AUDIO_SYMBOL(capture, library, AudioUnitUninitialize)) &&
			(AUDIO_SYMBOL(capture, library, AudioOutputUnitStart)) &&
			(AUDIO_SYMBOL(capture, library, AudioOutputUnitStop)) &&
			(AUDIO_SYMBOL(capture, library, AudioUnitRender)) &&
			(AUDIO_SYMBOL(capture, library, AudioConverterNew)) &&
			(AUDIO_SYMBOL(capture, library, AudioConverterDispose)) &&
			(AUDIO_SYMBOL(capture, library, AudioConverterReset)) &&
			(AUDIO_SYMBOL(capture, library, AudioConverterFillComplexBuffer));
	});
	return available;
}

enum { AudioInputBus = 1, AudioOutputBus = 0, AudioMaxSliceBytes = 1024 * 1024 };
enum { AudioConverterInputDry = 'dray' };

typedef struct {
	AudioUnit unit;
	DarlingAudioRing ring;
	DarlingAudioCursor cursor;
	dispatch_semaphore_t wake;
	atomic_bool running;
	UInt32 maxFrames;
	UInt32 channels;
	UInt32 frameBytes;
	void *discard;
} AudioProducer;

@interface DarlingAudioCaptureEngine ()
- (void)darling_deliverSlice:(DarlingAudioSlice)slice data:(const void *)data;
@end

__attribute__((visibility("hidden")))
@interface DarlingAudioSource : NSObject
{
@public
	AudioProducer producer;
	AudioDeviceID identifier;
	AudioStreamBasicDescription format;
	double secondsPerTick;
	pthread_t worker;
	BOOL initialized;
	BOOL startAttempted;
	BOOL hasWorker;
	NSMutableArray *streams;
}
- (BOOL)prepareDevice:(AudioDeviceID)device format:(AudioStreamBasicDescription)asbd;
- (BOOL)start;
- (void)stop;
@end

static OSStatus recordAudio(void *context, AudioUnitRenderActionFlags *flags,
	const AudioTimeStamp *stamp, UInt32 bus, UInt32 frames, AudioBufferList *unused)
{
	AudioProducer *producer = context;
	if (!frames || !atomic_load_explicit(&producer->running, memory_order_relaxed))
		return noErr;
	// GUESS: use the current host time if the unit supplies no host timestamp.
	uint64_t hostTime = (stamp->mFlags & kAudioTimeStampHostTimeValid) && stamp->mHostTime
		? stamp->mHostTime : mach_absolute_time();
	double sampleTime = stamp->mFlags & kAudioTimeStampSampleTimeValid ? stamp->mSampleTime : NAN;
	DarlingAudioSlice slice = DarlingAudioNextSlice(&producer->cursor, frames, hostTime, sampleTime);
	if (frames > producer->maxFrames)
	{
		DarlingAudioRingDrop(&producer->ring, frames);
		return kAudioUnitErr_TooManyFramesToProcess;
	}
	void *destination = DarlingAudioRingWrite(&producer->ring);
	// AUHAL still needs its current slice drained when the ring is full.
	AudioBufferList list = { 1, {{ producer->channels, frames * producer->frameBytes,
		destination ?: producer->discard }} };
	OSStatus status = capture.AudioUnitRender(producer->unit, flags, stamp, AudioInputBus, frames, &list);
	if (!destination || status != noErr)
	{
		DarlingAudioRingDrop(&producer->ring, frames);
		return status;
	}
	DarlingAudioRingPublish(&producer->ring, slice);
	dispatch_semaphore_signal(producer->wake);
	return noErr;
}

static void *consumeAudio(void *context)
{
	DarlingAudioSource *source = context;
	AudioProducer *producer = &source->producer;
	while (true)
	{
		dispatch_semaphore_wait(producer->wake, DISPATCH_TIME_FOREVER);
		if (!atomic_load_explicit(&producer->running, memory_order_acquire))
			break;
		DarlingAudioSlice slice;
		const void *data = DarlingAudioRingRead(&producer->ring, &slice);
		if (!data)
			continue;

		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		NSArray *streams;
		@synchronized (source) { streams = [source->streams copy]; }
		for (DarlingAudioCaptureEngine *engine in streams)
			[engine darling_deliverSlice: slice data: data];
		[streams release];
		[pool drain];
		DarlingAudioRingConsume(&producer->ring);
	}
	return NULL;
}

DARLING_PRIVATE_CAPTURE_CLASS(DarlingAudioSource);

@implementation DarlingAudioSource

- (BOOL)prepareDevice:(AudioDeviceID)device format:(AudioStreamBasicDescription)asbd
{
	identifier = device;
	format = asbd;
	mach_timebase_info_data_t clock;
	if (mach_timebase_info(&clock) != KERN_SUCCESS || !clock.denom)
		return NO;
	secondsPerTick = (double)clock.numer / clock.denom / 1e9;
	atomic_init(&producer.running, false);

	AudioComponentDescription description = { kAudioUnitType_Output, kAudioUnitSubType_HALOutput,
		kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = capture.AudioComponentFindNext(NULL, &description);
	if (!component || capture.AudioComponentInstanceNew(component, &producer.unit) != noErr)
		return NO;

	AudioUnit unit = producer.unit;
	UInt32 on = 1, off = 0;
	AURenderCallbackStruct callback = { recordAudio, &producer };
	if (capture.AudioUnitSetProperty(unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input,
			AudioInputBus, &on, sizeof(on)) != noErr ||
		capture.AudioUnitSetProperty(unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Output,
			AudioOutputBus, &off, sizeof(off)) != noErr ||
		capture.AudioUnitSetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global,
			AudioOutputBus, &device, sizeof(device)) != noErr ||
		capture.AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output,
			AudioInputBus, &asbd, sizeof(asbd)) != noErr ||
		capture.AudioUnitSetProperty(unit, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global,
			AudioOutputBus, &callback, sizeof(callback)) != noErr)
		return NO;

	UInt32 size = sizeof(producer.maxFrames);
	if (capture.AudioUnitGetProperty(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global,
			AudioOutputBus, &producer.maxFrames, &size) != noErr || !producer.maxFrames ||
		producer.maxFrames > AudioMaxSliceBytes / asbd.mBytesPerFrame)
		return NO;
	producer.channels = asbd.mChannelsPerFrame;
	producer.frameBytes = asbd.mBytesPerFrame;
	size_t sliceBytes = producer.maxFrames * producer.frameBytes;
	void *memory = calloc(DarlingAudioRingSlots + 1, sliceBytes);
	if (!memory)
		return NO;
	producer.discard = (unsigned char *)memory + DarlingAudioRingSlots * sliceBytes;
	DarlingAudioRingInit(&producer.ring, memory, sliceBytes);
	producer.wake = dispatch_semaphore_create(0);
	if (!producer.wake || capture.AudioUnitInitialize(unit) != noErr)
		return NO;
	initialized = YES;
	streams = [[NSMutableArray alloc] init];
	return YES;
}

- (BOOL)start
{
	atomic_store_explicit(&producer.running, true, memory_order_release);
	hasWorker = pthread_create(&worker, NULL, consumeAudio, self) == 0;
	if (!hasWorker)
		return NO;
	startAttempted = YES;
	return capture.AudioOutputUnitStart(producer.unit) == noErr;
}

- (void)stop
{
	if (!producer.unit)
		return;

	atomic_store_explicit(&producer.running, false, memory_order_release);
	if (hasWorker)
	{
		dispatch_semaphore_signal(producer.wake);
		pthread_join(worker, NULL);
		hasWorker = NO;
	}
	// The unit must be disposed before its callback context can be freed.
	if (startAttempted)
		capture.AudioOutputUnitStop(producer.unit);
	if (initialized)
		capture.AudioUnitUninitialize(producer.unit);
	capture.AudioComponentInstanceDispose(producer.unit);
	producer.unit = NULL;
}

- (void)dealloc
{
	[self stop];
	if (producer.wake)
		dispatch_release(producer.wake);
	free(producer.ring.memory);
	[streams release];
	[super dealloc];
}

@end

__attribute__((visibility("hidden")))
@interface DarlingAudioDelivery : NSObject
{
@public
	atomic_bool active;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingAudioDelivery);

@implementation DarlingAudioDelivery
@end

struct DarlingAudioStream {
	AVCaptureAudioDataOutput *output;
	AVCaptureConnection *connection;
	AVCaptureDevice *device;
	DarlingAudioSource *source;
	DarlingAudioDelivery *delivery;
	CMAudioFormatDescriptionRef description;
	AudioConverterRef converter;
	DarlingAudioPCM pcm;
	DarlingAudioTimeline timeline;
	UInt32 capacity;
	AudioBufferList *buffers;
	unsigned char *bytes;
};

static NSMutableDictionary *sources;
static pthread_mutex_t sourcesLock = PTHREAD_MUTEX_INITIALIZER;

static void clearConversion(struct DarlingAudioStream *stream)
{
	if (stream->converter)
		capture.AudioConverterDispose(stream->converter);
	if (stream->description)
		CFRelease(stream->description);
	free(stream->buffers);
	free(stream->bytes);
	stream->converter = NULL;
	stream->description = NULL;
	stream->buffers = NULL;
	stream->bytes = NULL;
}

static BOOL prepareConversion(struct DarlingAudioStream *stream, DarlingAudioSource *source)
{
	AudioStreamBasicDescription native = source->format;
	AudioStreamBasicDescription target = [stream->output darling_formatForNative: &native];
	stream->pcm = sampleLayout(target);
	if (!DarlingAudioTimelineInit(&stream->timeline, target.mSampleRate))
		return NO;
	UInt32 count = stream->pcm.planar ? stream->pcm.channels : 1;
	size_t frameBytes = target.mBytesPerFrame * count;
	double frames = ceil(source->producer.maxFrames * target.mSampleRate / native.mSampleRate);
	// Leave room for the resampler's fractional frame and filter carry.
	if (target.mSampleRate != native.mSampleRate)
		frames += 64;
	if (!frameBytes || frames > AudioMaxSliceBytes / frameBytes)
		return NO;
	stream->capacity = (UInt32)frames;
	stream->buffers = calloc(1, offsetof(AudioBufferList, mBuffers) + count * sizeof(AudioBuffer));
	stream->bytes = malloc(stream->capacity * frameBytes);
	if (!stream->buffers || !stream->bytes)
		return NO;
	stream->buffers->mNumberBuffers = count;
	if (CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &target, 0, NULL, 0, NULL, NULL,
			&stream->description) != noErr)
		return NO;
	return !memcmp(&native, &target, sizeof(native)) ||
		capture.AudioConverterNew(&native, &target, &stream->converter) == noErr;
}

typedef struct {
	const unsigned char *data;
	UInt32 frames;
	UInt32 frameBytes;
	UInt32 channels;
} ConverterInput;

static OSStatus converterInput(AudioConverterRef converter, UInt32 *packets, AudioBufferList *list,
	AudioStreamPacketDescription **descriptions, void *context)
{
	ConverterInput *input = context;
	UInt32 frames = *packets < input->frames ? *packets : input->frames;
	*packets = frames;
	if (!frames)
		return AudioConverterInputDry;
	list->mNumberBuffers = 1;
	list->mBuffers[0] = (AudioBuffer){ input->channels, frames * input->frameBytes, (void *)input->data };
	input->data += frames * input->frameBytes;
	input->frames -= frames;
	return noErr;
}

static UInt32 convertSlice(struct DarlingAudioStream *stream, const void *data, UInt32 frames)
{
	AudioBufferList *buffers = stream->buffers;
	if (!stream->converter)
	{
		size_t bytes = frames * stream->pcm.bytesPerFrame;
		memcpy(stream->bytes, data, bytes);
		buffers->mBuffers[0] = (AudioBuffer){ stream->pcm.channels, (UInt32)bytes, stream->bytes };
		return frames;
	}

	UInt32 capacityBytes = stream->capacity * stream->pcm.bytesPerFrame;
	for (UInt32 index = 0; index < buffers->mNumberBuffers; ++index)
		buffers->mBuffers[index] = (AudioBuffer){
			stream->pcm.planar ? 1 : stream->pcm.channels, capacityBytes, stream->bytes + index * capacityBytes
		};

	AudioStreamBasicDescription native = stream->source->format;
	ConverterInput input = { data, frames, native.mBytesPerFrame, native.mChannelsPerFrame };
	UInt32 output = stream->capacity;
	OSStatus status = capture.AudioConverterFillComplexBuffer(stream->converter, converterInput, &input,
		&output, buffers, NULL);
	return status == noErr || status == AudioConverterInputDry ? output : 0;
}

static CMSampleBufferRef makeSample(struct DarlingAudioStream *stream, UInt32 frames, int64_t time)
{
	CMSampleTimingInfo timing = {
		CMTimeMake(stream->timeline.frameDuration, stream->timeline.timescale),
		CMTimeMake(time, stream->timeline.timescale),
		kCMTimeInvalid
	};
	size_t sampleSize = stream->pcm.bytesPerFrame;
	CMSampleBufferRef sample = NULL;
	if (CMSampleBufferCreate(kCFAllocatorDefault, NULL, false, NULL, NULL, stream->description, frames,
			1, &timing, stream->pcm.planar ? 0 : 1, stream->pcm.planar ? NULL : &sampleSize, &sample) != noErr)
		return NULL;
	if (CMSampleBufferSetDataBufferFromAudioBufferList(sample, kCFAllocatorDefault, kCFAllocatorDefault,
			0, stream->buffers) != noErr || CMSampleBufferSetDataReady(sample) != noErr)
	{
		CFRelease(sample);
		return NULL;
	}
	return sample;
}

DARLING_PRIVATE_CAPTURE_CLASS(DarlingAudioCaptureEngine);

@implementation DarlingAudioCaptureEngine

- (instancetype)initWithDevice:(AVCaptureDevice *)device connection:(AVCaptureConnection *)connection
{
	self = [super init];
	if (!self)
		return nil;
	_stream = calloc(1, sizeof(*_stream));
	if (!_stream)
	{
		[self release];
		return nil;
	}
	_stream->device = [device retain];
	_stream->connection = [connection retain];
	_stream->output = [(AVCaptureAudioDataOutput *)[connection output] retain];
	_stream->delivery = [[DarlingAudioDelivery alloc] init];
	atomic_init(&_stream->delivery->active, false);
	return self;
}

- (BOOL)start
{
	AudioDeviceID identifier = DarlingAudioDeviceID(_stream->device);
	if (identifier == kAudioObjectUnknown || !loadCapture())
		return NO;
	const AudioStreamBasicDescription *format = CMAudioFormatDescriptionGetStreamBasicDescription(
		DarlingAudioFormatDescription([_stream->device activeFormat]));
	if (!format)
		return NO;

	pthread_mutex_lock(&sourcesLock);
	if (!sources)
		sources = [[NSMutableDictionary alloc] init];
	NSNumber *key = [NSNumber numberWithUnsignedInt: identifier];
	DarlingAudioSource *source = [sources objectForKey: key];
	BOOL newSource = !source;
	if (newSource)
	{
		source = [[DarlingAudioSource alloc] init];
		if (![source prepareDevice: identifier format: *format])
		{
			[source release];
			pthread_mutex_unlock(&sourcesLock);
			return NO;
		}
	}
	BOOL ready = prepareConversion(_stream, source);
	if (ready && newSource)
		ready = [source start];
	if (ready)
	{
		_stream->source = source;
		[_stream->connection darling_setAudioChannelCount: _stream->pcm.channels];
		atomic_store(&_stream->delivery->active, true);
		@synchronized (source) { [source->streams addObject: self]; }
		if (newSource)
			[sources setObject: source forKey: key];
	}
	else
		clearConversion(_stream);
	if (newSource)
		[source release];
	pthread_mutex_unlock(&sourcesLock);
	return ready;
}

- (void)darling_deliverSlice:(DarlingAudioSlice)slice data:(const void *)data
{
	@synchronized (self)
	{
		struct DarlingAudioStream *stream = _stream;
		DarlingAudioSource *source = stream->source;
		if (!source || DarlingAudioDeviceID(stream->device) != source->identifier)
			return;
		BOOL gap = DarlingAudioTimelineAnchor(&stream->timeline, slice, source->format.mSampleRate,
			source->secondsPerTick);
		if (gap && stream->converter)
			capture.AudioConverterReset(stream->converter);

		UInt32 frames = convertSlice(stream, data, slice.frames);
		int64_t time = DarlingAudioTimelineAdvance(&stream->timeline, frames);
		if (!frames || ![stream->connection darling_deliveryEnabled])
			return;

		NSArray *channels = [stream->connection darling_audioChannelsWithCount: stream->pcm.channels];
		for (UInt32 index = 0; index < stream->pcm.channels; ++index)
		{
			AVCaptureAudioChannel *channel = [channels objectAtIndex: index];
			float average, peak;
			DarlingAudioGainAndLevels(&stream->pcm, stream->buffers->mBuffers[stream->pcm.planar ? index : 0].mData,
				index, frames, [channel volume], [channel isEnabled], &average, &peak);
			[channel darling_setAverage: average peak: peak];
		}

		AVCaptureAudioDataOutput *output = stream->output;
		NSUInteger generation;
		dispatch_queue_t queue = [output darling_copyDelegateQueue: &generation];
		if (!queue)
			return;
		if ([output darling_reserveDelivery])
		{
			CMSampleBufferRef sample = makeSample(stream, frames, time);
			if (sample)
			{
				AVCaptureConnection *connection = stream->connection;
				DarlingAudioDelivery *delivery = stream->delivery;
				AVCaptureDevice *device = stream->device;
				AudioDeviceID identifier = source->identifier;
				dispatch_async(queue, ^{
					NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
					@try
					{
						if (atomic_load(&delivery->active) && DarlingAudioDeviceID(device) == identifier &&
							[connection isActive] && [connection darling_deliveryEnabled])
						{
							id delegate = [output darling_delegateForGeneration: generation];
							if ([delegate respondsToSelector: @selector(captureOutput:didOutputSampleBuffer:fromConnection:)])
								[delegate captureOutput: output didOutputSampleBuffer: sample fromConnection: connection];
						}
					}
					@finally
					{
						CFRelease(sample);
						[output darling_finishDelivery];
						[pool drain];
					}
				});
			}
			else
				[output darling_finishDelivery];
		}
		dispatch_release(queue);
	}
}

- (void)stop
{
	if (!_stream)
		return;
	DarlingAudioSource *source;
	@synchronized (self)
	{
		atomic_store(&_stream->delivery->active, false);
		source = _stream->source;
		_stream->source = nil;
		[_stream->connection darling_setAudioChannelCount: 0];
		clearConversion(_stream);
	}
	if (!source)
		return;

	// The worker can hold a snapshot of this subscriber. Release its lock before joining.
	pthread_mutex_lock(&sourcesLock);
	BOOL last;
	@synchronized (source)
	{
		[source->streams removeObjectIdenticalTo: self];
		last = !source->streams.count;
	}
	if (last)
	{
		[source stop];
		[sources removeObjectForKey: [NSNumber numberWithUnsignedInt: source->identifier]];
	}
	pthread_mutex_unlock(&sourcesLock);
}

- (void)dealloc
{
	if (_stream)
	{
		[self stop];
		[_stream->connection release];
		[_stream->device release];
		[_stream->output release];
		[_stream->delivery release];
		free(_stream);
	}
	[super dealloc];
}

@end
