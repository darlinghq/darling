// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/AudioHardware.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "private_sound_input.h"

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL %d: %s\n", __LINE__, #test); ++failures; } } while (0)

static id audioString(AudioDeviceID device, AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	CFStringRef result = NULL;
	UInt32 size = sizeof(result);
	if (AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &result) != noErr)
		return nil;
	return [(NSString *)result autorelease];
}

static NSDictionary *inputDevices(AudioDeviceID *defaultInput)
{
	AudioObjectPropertyAddress address = {
		kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
	};
	UInt32 size = sizeof(*defaultInput);
	AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, defaultInput);
	address.mSelector = kAudioHardwarePropertyDevices;
	size = 0;
	NSMutableDictionary *inputs = [NSMutableDictionary dictionary];
	if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &address, 0, NULL, &size) != noErr || !size)
		return inputs;
	AudioDeviceID *ids = malloc(size);
	if (!ids)
	{
		CHECK(ids);
		return inputs;
	}
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, ids) == noErr)
	{
		for (UInt32 index = 0; index < size / sizeof(*ids); ++index)
		{
			AudioObjectPropertyAddress config = { kAudioDevicePropertyStreamConfiguration,
				kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster };
			UInt32 length = 0;
			if (AudioObjectGetPropertyDataSize(ids[index], &config, 0, NULL, &length) != noErr ||
				length < offsetof(AudioBufferList, mBuffers))
				continue;
			AudioBufferList *buffers = malloc(length);
			if (!buffers)
			{
				CHECK(buffers);
				break;
			}
			BOOL input = NO;
			if (AudioObjectGetPropertyData(ids[index], &config, 0, NULL, &length, buffers) == noErr &&
				length >= offsetof(AudioBufferList, mBuffers) &&
				buffers->mNumberBuffers <= (length - offsetof(AudioBufferList, mBuffers)) / sizeof(AudioBuffer))
				for (UInt32 bus = 0; bus < buffers->mNumberBuffers; ++bus)
					input = input || buffers->mBuffers[bus].mNumberChannels > 0;
			free(buffers);
			if (input)
			{
				NSString *uid = audioString(ids[index], kAudioDevicePropertyDeviceUID);
				if (uid)
					[inputs setObject: [NSNumber numberWithUnsignedInt: ids[index]] forKey: uid];
			}
		}
	}
	free(ids);
	return inputs;
}

typedef struct {
	NSUInteger count;
	NSUInteger gaps;
	BOOL invalid;
	double rate;
	double firstArrival, lastArrival;
	CMTime end;
	CMItemCount subsequentFrames;
} Recording;

@interface AudioCaptureProbe : NSObject <AVCaptureAudioDataOutputSampleBufferDelegate>
{
@public
	dispatch_queue_t queue;
	Recording recording;
	CMSampleBufferRef saved;
	AVCaptureSession *stopSession;
	dispatch_semaphore_t stopped;
	NSUInteger starts, stops, runningChanges;
	AudioFormatFlags expectedFlags;
	UInt32 expectedChannels, expectedBits;
	double expectedRate;
}
- (Recording)read;
- (void)reset;
@end

@implementation AudioCaptureProbe
- (instancetype)init
{
	self = [super init];
	if (self)
	{
		queue = dispatch_queue_create("org.darlinghq.tests.audio-capture", DISPATCH_QUEUE_SERIAL);
		stopped = dispatch_semaphore_create(0);
	}
	return self;
}

- (void)reset
{
	dispatch_sync(queue, ^{ recording = (Recording){ 0 }; });
}

- (Recording)read
{
	__block Recording snapshot;
	dispatch_sync(queue, ^{ snapshot = recording; });
	return snapshot;
}

- (void)started:(NSNotification *)notification { ++starts; }
- (void)stopped:(NSNotification *)notification { ++stops; }

- (void)observeValueForKeyPath:(NSString *)key ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	++runningChanges;
}

- (void)captureOutput:(AVCaptureOutput *)output didOutputSampleBuffer:(CMSampleBufferRef)sample
	fromConnection:(AVCaptureConnection *)connection
{
	CMItemCount frames = CMSampleBufferGetNumSamples(sample);
	const AudioStreamBasicDescription *format =
		CMAudioFormatDescriptionGetStreamBasicDescription(CMSampleBufferGetFormatDescription(sample));
	CMBlockBufferRef data = CMSampleBufferGetDataBuffer(sample);
	CMTime time = CMSampleBufferGetPresentationTimeStamp(sample);
	CMTime duration = CMSampleBufferGetDuration(sample);
	CMSampleTimingInfo timing;
	OSStatus timingError = CMSampleBufferGetSampleTimingInfo(sample, 0, &timing);
	if (!format || frames <= 0 || !data || timingError || !CMTIME_IS_NUMERIC(time) ||
		!CMTIME_IS_NUMERIC(duration) || format->mFormatID != kAudioFormatLinearPCM ||
		(format->mFormatFlags & expectedFlags) != expectedFlags ||
		(expectedRate && format->mSampleRate != expectedRate) ||
		(expectedChannels && format->mChannelsPerFrame != expectedChannels) ||
		(expectedBits && format->mBitsPerChannel != expectedBits) ||
		fabs(CMTimeGetSeconds(timing.duration) - 1 / format->mSampleRate) > 1e-8 ||
		fabs(CMTimeGetSeconds(duration) - frames / format->mSampleRate) > 1e-8 ||
		CMBlockBufferGetDataLength(data) != (size_t)frames * format->mChannelsPerFrame * (format->mBitsPerChannel / 8) ||
		(!(format->mFormatFlags & kAudioFormatFlagIsNonInterleaved) &&
		 CMSampleBufferGetSampleSize(sample, 0) != format->mBytesPerFrame) ||
		[connection output] != output)
	{
		recording.invalid = YES;
		return;
	}

	double arrival = CFAbsoluteTimeGetCurrent();
	if (!recording.count)
	{
		recording.firstArrival = arrival;
		recording.rate = format->mSampleRate;
	}
	else
	{
		if (CMTimeCompare(time, recording.end) != 0)
			++recording.gaps;
		recording.subsequentFrames += frames;
	}
	CMTime before = CMClockGetTime(CMClockGetHostTimeClock());
	if (fabs(CMTimeGetSeconds(CMTimeSubtract(before, time))) > 3)
		recording.invalid = YES;
	recording.end = CMTimeAdd(time, duration);
	recording.lastArrival = arrival;
	++recording.count;
	if (!saved)
		saved = (CMSampleBufferRef)CFRetain(sample);
	if (stopSession)
	{
		AVCaptureSession *session = stopSession;
		stopSession = nil;
		[session stopRunning];
		dispatch_semaphore_signal(stopped);
	}
}

- (void)dealloc
{
	if (saved)
		CFRelease(saved);
	dispatch_release(stopped);
	dispatch_release(queue);
	[super dealloc];
}
@end

static AVCaptureAudioDataOutput *outputWithProbe(AudioCaptureProbe *probe)
{
	AVCaptureAudioDataOutput *output = [[[AVCaptureAudioDataOutput alloc] init] autorelease];
	[output setSampleBufferDelegate: probe queue: probe->queue];
	return output;
}

static BOOL waitForFrames(AudioCaptureProbe *probe, NSTimeInterval duration, NSTimeInterval timeout)
{
	NSTimeInterval deadline = CFAbsoluteTimeGetCurrent() + timeout;
	do {
		Recording value = [probe read];
		if (value.count > 1 && value.lastArrival - value.firstArrival >= duration)
			return YES;
		usleep(10000);
	} while (CFAbsoluteTimeGetCurrent() < deadline);
	return NO;
}

static void testInvalidArguments(void)
{
	NSError *error = nil;
	AVCaptureDevice *missing = nil;
	CHECK(![AVCaptureDeviceInput deviceInputWithDevice: missing error: &error]);
	CHECK([error.domain isEqualToString: AVFoundationErrorDomain] && error.code == AVErrorDeviceNotConnected);

	AVCaptureAudioDataOutput *output = [[[AVCaptureAudioDataOutput alloc] init] autorelease];
	BOOL caught = NO;
	@try
	{
		[output setAudioSettings: [NSDictionary dictionaryWithObject: [NSNumber numberWithUnsignedInt: kAudioFormatMPEG4AAC]
			forKey: AVFormatIDKey]];
	}
	@catch (NSException *exception)
	{
		caught = [exception.name isEqualToString: NSInvalidArgumentException];
	}
	CHECK(caught);
	AVCaptureSession *empty = [[AVCaptureSession alloc] init];
	[empty addOutput: output];
	[empty startRunning];
	CHECK(!empty.isRunning && !empty.connections.count && !output.connections.count);
	[empty release];
}

static AVCaptureDevice *testDevices(void)
{
	AudioDeviceID defaultID = kAudioObjectUnknown;
	NSDictionary *hal = inputDevices(&defaultID);
	NSArray *microphones = [AVCaptureDevice devicesWithMediaType: AVMediaTypeAudio];
	NSArray *cameras = [AVCaptureDevice devicesWithMediaType: AVMediaTypeVideo];
	NSArray *allDevices = [AVCaptureDevice devices];
	AVCaptureDevice *selected = [AVCaptureDevice defaultDeviceWithMediaType: AVMediaTypeAudio];

	CHECK(microphones.count == hal.count);
	CHECK([AVCaptureDevice devicesWithMediaType: AVMediaTypeText].count == 0);
	CHECK(![AVCaptureDevice defaultDeviceWithMediaType: AVMediaTypeText]);
	for (AVCaptureDevice *camera in cameras)
	{
		CHECK([allDevices containsObject: camera]);
		CHECK([AVCaptureDevice deviceWithUniqueID: [camera uniqueID]] == camera);
	}
	for (AVCaptureDevice *device in microphones)
	{
		AudioDeviceID identifier = [[hal objectForKey: device.uniqueID] unsignedIntValue];
		CHECK(identifier != kAudioObjectUnknown);
		CHECK([allDevices containsObject: device] && [device isConnected]);
		CHECK([device hasMediaType: AVMediaTypeAudio] && ![device hasMediaType: AVMediaTypeVideo]);
		CHECK(device.position == AVCaptureDevicePositionUnspecified);
		CHECK([device.deviceType isEqualToString: AVCaptureDeviceTypeMicrophone]);
		CHECK([device.localizedName isEqual: audioString(identifier, kAudioObjectPropertyName)]);
		NSString *model = audioString(identifier, kAudioDevicePropertyModelUID);
		CHECK(model ? [device.modelID isEqualToString: model] : device.modelID.length > 0);
		NSString *manufacturer = audioString(identifier, kAudioObjectPropertyManufacturer);
		if (manufacturer)
			CHECK([device.manufacturer isEqualToString: manufacturer]);
		AudioObjectPropertyAddress transportAddress = { kAudioDevicePropertyTransportType,
			kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
		UInt32 transport = 0, transportSize = sizeof(transport);
		if (AudioObjectGetPropertyData(identifier, &transportAddress, 0, NULL, &transportSize, &transport) == noErr)
			CHECK(device.transportType == (int32_t)transport);
		if (identifier == defaultID)
			CHECK(device == selected);
		CHECK([AVCaptureDevice deviceWithUniqueID: device.uniqueID] == device);
		NSError *error = nil;
		BOOL locked = [device lockForConfiguration: &error];
		CHECK(locked && !error && device.formats.count > 0);
		if (locked)
		{
			AVCaptureDeviceFormat *format = device.activeFormat;
			CHECK(format && CMFormatDescriptionGetMediaType(format.formatDescription) == kCMMediaType_Audio);
			CHECK(format.videoSupportedFrameRateRanges.count == 0);
			[device setActiveFormat: format];
			CHECK(device.activeFormat == format);
			[device unlockForConfiguration];
		}
	}
	if (defaultID == kAudioObjectUnknown)
		CHECK(!selected);
	else if (hal.count)
		CHECK(selected);

	for (NSString *type in [NSArray arrayWithObjects: AVCaptureDeviceTypeMicrophone, AVCaptureDeviceTypeBuiltInMicrophone, nil])
	{
		NSArray *types = [NSArray arrayWithObject: type];
		for (id media in [NSArray arrayWithObjects: AVMediaTypeAudio, [NSNull null], nil])
		{
			AVMediaType filter = media == [NSNull null] ? nil : media;
			AVCaptureDeviceDiscoverySession *discovery = [AVCaptureDeviceDiscoverySession
				discoverySessionWithDeviceTypes: types mediaType: filter position: AVCaptureDevicePositionUnspecified];
			CHECK([discovery.devices isEqualToArray: microphones]);
			CHECK([AVCaptureDevice defaultDeviceWithDeviceType: type mediaType: filter
				position: AVCaptureDevicePositionUnspecified] == selected);
		}
	}
	AVCaptureDeviceDiscoverySession *cameraDiscovery = [AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes:
		[NSArray arrayWithObject: AVCaptureDeviceTypeBuiltInWideAngleCamera] mediaType: nil
		position: AVCaptureDevicePositionUnspecified];
	for (AVCaptureDevice *device in cameraDiscovery.devices)
		CHECK([device hasMediaType: AVMediaTypeVideo]);
	AVCaptureDeviceDiscoverySession *mixed = [AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes:
		[NSArray arrayWithObjects: AVCaptureDeviceTypeMicrophone, AVCaptureDeviceTypeBuiltInWideAngleCamera, nil]
		mediaType: nil position: AVCaptureDevicePositionUnspecified];
	CHECK([mixed.devices isEqualToArray: [microphones arrayByAddingObjectsFromArray: cameraDiscovery.devices]]);
	AVCaptureDevice *held = selected ?: [microphones firstObject];
	if (held)
	{
		NSString *uid = held.uniqueID;
		BOOL identities[4] = { NO };
		// Store each result in its own location so worker assertions need no shared counter.
		BOOL *results = identities;
		dispatch_apply(4, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t index) {
			NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
			results[index] = [AVCaptureDevice deviceWithUniqueID: uid] == held;
			[pool drain];
		});
		for (unsigned index = 0; index < 4; ++index)
			CHECK(identities[index]);
	}
	return held;
}

// --camera: also add the default camera to the session. ctest runs the test without it.
// --real-microphone: record from the default input of the user's sound server.
static BOOL useCamera;

static void testCapture(AVCaptureDevice *microphone)
{
	AVCaptureSession *session = [[AVCaptureSession alloc] init];
	AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice: microphone error: NULL];
	CHECK(input && input.ports.count == 1 && input.device == microphone);
	AVCaptureInputPort *port = [input.ports firstObject];
	CHECK(port.input == input && port.isEnabled && [port.mediaType isEqualToString: AVMediaTypeAudio]);
	CHECK(port.formatDescription == microphone.activeFormat.formatDescription);
	const AudioStreamBasicDescription *native = CMAudioFormatDescriptionGetStreamBasicDescription(port.formatDescription);
	if (!input || !native)
	{
		[session release];
		return;
	}

	AudioCaptureProbe *probe = [[AudioCaptureProbe alloc] init];
	probe->expectedRate = native->mSampleRate;
	probe->expectedChannels = native->mChannelsPerFrame;
	probe->expectedBits = 16;
	probe->expectedFlags = kAudioFormatFlagIsSignedInteger;
	AVCaptureAudioDataOutput *output = outputWithProbe(probe);
	CHECK([session canAddOutput: output]);
	[session addOutput: output];
	CHECK(output.connections.count == 0);
	[session addInput: input];
	AVCaptureDeviceInput *duplicate = [AVCaptureDeviceInput deviceInputWithDevice: microphone error: NULL];
	CHECK(![session canAddInput: duplicate]);
	AVCaptureConnection *connection = [output connectionWithMediaType: AVMediaTypeAudio];
	CHECK(connection && session.connections.count == 1 && [connection.inputPorts firstObject] == port);
	CHECK(![output connectionWithMediaType: AVMediaTypeVideo]);
	CHECK(connection.audioChannels.count == native->mChannelsPerFrame);
	AVCaptureAudioChannel *channel = [connection.audioChannels firstObject];
	CHECK(channel.isEnabled && channel.volume == 1);

	AVCaptureDevice *camera = useCamera ? [AVCaptureDevice defaultDeviceWithMediaType: AVMediaTypeVideo] : nil;
	if (camera)
	{
		AVCaptureDeviceInput *videoInput = [AVCaptureDeviceInput deviceInputWithDevice: camera error: NULL];
		AVCaptureVideoDataOutput *videoOutput = [[[AVCaptureVideoDataOutput alloc] init] autorelease];
		CHECK([session canAddInput: videoInput]);
		[session addOutput: videoOutput];
		[session addInput: videoInput];
		CHECK([videoOutput connectionWithMediaType: AVMediaTypeVideo].inputPorts.count == 1);
		CHECK(![videoOutput connectionWithMediaType: AVMediaTypeAudio]);
		CHECK([output connectionWithMediaType: AVMediaTypeAudio] == connection);
		[session removeInput: videoInput];
		CHECK(videoOutput.connections.count == 0);
		[session removeOutput: videoOutput];
	}

	NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
	[center addObserver: probe selector: @selector(started:) name: AVCaptureSessionDidStartRunningNotification object: session];
	[center addObserver: probe selector: @selector(stopped:) name: AVCaptureSessionDidStopRunningNotification object: session];
	[session addObserver: probe forKeyPath: @"running" options: 0 context: NULL];
	[session startRunning];
	CHECK(session.isRunning && connection.isActive && probe->starts == 1 && probe->runningChanges == 1);
	CHECK(waitForFrames(probe, 0.8, 2));
	Recording recording = [probe read];
	CHECK(!recording.invalid && recording.gaps == 0);
	CHECK(recording.lastArrival > recording.firstArrival);
	if (recording.lastArrival > recording.firstArrival)
		CHECK(fabs(recording.subsequentFrames / (recording.lastArrival - recording.firstArrival) / recording.rate - 1) < 0.05);

	AudioCaptureProbe *converted = [[AudioCaptureProbe alloc] init];
	converted->expectedRate = native->mSampleRate == 24000 ? 32000 : 24000;
	converted->expectedChannels = 2;
	converted->expectedBits = 32;
	converted->expectedFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsBigEndian | kAudioFormatFlagIsNonInterleaved;
	AVCaptureAudioDataOutput *secondOutput = outputWithProbe(converted);
	secondOutput.audioSettings = [NSDictionary dictionaryWithObjectsAndKeys:
		[NSNumber numberWithUnsignedInt: kAudioFormatLinearPCM], AVFormatIDKey,
		[NSNumber numberWithDouble: converted->expectedRate], AVSampleRateKey,
		[NSNumber numberWithInt: 2], AVNumberOfChannelsKey, [NSNumber numberWithInt: 32], AVLinearPCMBitDepthKey,
		[NSNumber numberWithBool: YES], AVLinearPCMIsFloatKey, [NSNumber numberWithBool: YES], AVLinearPCMIsBigEndianKey,
		[NSNumber numberWithBool: YES], AVLinearPCMIsNonInterleaved, nil];

	[session beginConfiguration];
	[session addOutput: secondOutput];
	CHECK(secondOutput.connections.count == 0);
	[session commitConfiguration];
	CHECK([secondOutput connectionWithMediaType: AVMediaTypeAudio].audioChannels.count == 2);
	CHECK(waitForFrames(converted, 0.12, 1));
	CHECK(![converted read].invalid && [converted read].gaps == 0);

	AVCaptureSession *otherSession = [[AVCaptureSession alloc] init];
	AudioCaptureProbe *other = [[AudioCaptureProbe alloc] init];
	[otherSession addInput: duplicate];
	[otherSession addOutput: outputWithProbe(other)];
	[otherSession startRunning];
	NSUInteger primaryCount = [probe read].count;
	CHECK(otherSession.isRunning && waitForFrames(other, 0.12, 1));
	CHECK(![other read].invalid && [probe read].count > primaryCount);
	[otherSession release];
	[other release];

	channel.enabled = NO;
	channel.volume = 0.5;
	CHECK(!channel.isEnabled && channel.volume == 0.5);
	usleep(80000);
	CHECK(channel.averagePowerLevel <= -160 && channel.peakHoldLevel <= -160);
	channel.enabled = YES;
	channel.volume = 1;

	connection.enabled = NO;
	primaryCount = [probe read].count;
	usleep(60000);
	CHECK([probe read].count == primaryCount);
	connection.enabled = YES;
	[probe reset];
	CHECK(waitForFrames(probe, 0.04, 1));
	port.enabled = NO;
	primaryCount = [probe read].count;
	usleep(60000);
	CHECK([probe read].count == primaryCount);
	port.enabled = YES;

	[session removeOutput: secondOutput];
	CHECK(secondOutput.connections.count == 0);
	[session beginConfiguration];
	[session removeInput: input];
	CHECK([output connectionWithMediaType: AVMediaTypeAudio] == connection);
	[session commitConfiguration];
	CHECK(session.connections.count == 0 && !connection.isActive);
	[session addInput: input];
	CHECK([output connectionWithMediaType: AVMediaTypeAudio].isActive);

	// Stop directly in delivery and start again from the caller.
	dispatch_sync(probe->queue, ^{ probe->stopSession = session; });
	CHECK(dispatch_semaphore_wait(probe->stopped, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC)) == 0);
	CHECK(!session.isRunning && probe->stops == 1 && probe->runningChanges == 2);
	if (session.isRunning)
		[session stopRunning];
	[probe reset];
	[session startRunning];
	CHECK(waitForFrames(probe, 0.04, 1));
	[session stopRunning];
	size_t length = probe->saved ? CMBlockBufferGetDataLength(CMSampleBufferGetDataBuffer(probe->saved)) : 0;
	unsigned char retainedByte = 0;
	CHECK(length && CMBlockBufferCopyDataBytes(CMSampleBufferGetDataBuffer(probe->saved),
		length - 1, 1, &retainedByte) == noErr);
	if (probe->saved)
	{
		CMItemCount count = CMSampleBufferGetNumSamples(probe->saved);
		CMSampleTimingInfo timing;
		CHECK(CMSampleBufferGetSampleSize(probe->saved, count) == 0);
		CHECK(CMSampleBufferGetSampleTimingInfo(probe->saved, count, &timing) == kCMSampleBufferError_SampleIndexOutOfRange);
		CHECK(CMSampleBufferGetSampleTimingInfo(probe->saved, count - 1, &timing) == noErr);
		CHECK(CMTimeCompare(CMTimeAdd(timing.presentationTimeStamp, timing.duration),
			CMTimeAdd(CMSampleBufferGetPresentationTimeStamp(probe->saved), CMSampleBufferGetDuration(probe->saved))) == 0);
	}

	[session removeObserver: probe forKeyPath: @"running"];
	[center removeObserver: probe];
	[probe release];
	CHECK(![output sampleBufferDelegate]);
	[converted release];
	[session release];
}

static void testRepeatedStartStop(AVCaptureDevice *device)
{
	AVCaptureSession *session = [[AVCaptureSession alloc] init];
	AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice: device error: NULL];
	AVCaptureAudioDataOutput *output = [[AVCaptureAudioDataOutput alloc] init];
	[session addInput: input];
	[session addOutput: output];
	for (unsigned iteration = 0; iteration < 100; ++iteration)
	{
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		[session startRunning];
		CHECK(session.isRunning && [output connectionWithMediaType: AVMediaTypeAudio].isActive);
		[session stopRunning];
		CHECK(!session.isRunning && ![output connectionWithMediaType: AVMediaTypeAudio].isActive);
		[pool drain];
		if (failures)
			break;
	}
	[output release];
	[session release];
}

int main(int argc, const char *argv[])
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	useCamera = argc == 2 && !strcmp(argv[1], "--camera");
	testInvalidArguments();
	AVCaptureDevice *device = testDevices();
	BOOL skipped = NO;
	if (device && !sound_input_allowed(argc, argv))
		skipped = YES;
	else if (device && argc == 2 && !strcmp(argv[1], "--cycles"))
		testRepeatedStartStop(device);
	else if (device)
		testCapture(device);
	else
		puts("Capture part was not run (no input device).");
	puts(failures ? "FAILED" : skipped ? "SKIPPED" : "PASS");
	[pool drain];
	return failures ? 1 : skipped ? SOUND_INPUT_SKIP : 0;
}
