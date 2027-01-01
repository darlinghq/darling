// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DARLING_AUDIO_CAPTURE_H
#define DARLING_AUDIO_CAPTURE_H

#import <AVFoundation/AVCaptureAudioDataOutput.h>
#import <AVFoundation/AVCaptureAudioChannel.h>
#import <AVFoundation/AVCaptureDevice.h>
#import "../DarlingCaptureGraph.h"
#import <AudioToolbox/AudioFormat.h>
#import <CoreAudio/AudioHardware.h>

BOOL DarlingAudioHasDefaultInput(void);
NSArray<AVCaptureDevice *> *DarlingAudioDevices(void);
AVCaptureDevice *DarlingAudioDefaultDevice(void);
BOOL DarlingAudioIsDevice(AVCaptureDevice *device);
BOOL DarlingAudioDeviceConnected(AVCaptureDevice *device);
NSString *DarlingAudioDeviceModel(AVCaptureDevice *device);
NSString *DarlingAudioDeviceManufacturer(AVCaptureDevice *device);
int32_t DarlingAudioDeviceTransport(AVCaptureDevice *device);
AudioDeviceID DarlingAudioDeviceID(AVCaptureDevice *device);
CMFormatDescriptionRef DarlingAudioFormatDescription(AVCaptureDeviceFormat *format);
BOOL DarlingAudioParseSettings(NSDictionary *settings, const AudioStreamBasicDescription *native,
	AudioStreamBasicDescription *result);

@interface AVCaptureConnection (DarlingAudioCapture)
- (NSArray *)darling_audioChannelsWithCount:(NSUInteger)count;
- (void)darling_setAudioChannelCount:(NSUInteger)count;
@end

@interface AVCaptureAudioDataOutput (DarlingAudioCapture)
- (dispatch_queue_t)darling_copyDelegateQueue:(NSUInteger *)generation;
- (id<AVCaptureAudioDataOutputSampleBufferDelegate>)darling_delegateForGeneration:(NSUInteger)generation;
- (AudioStreamBasicDescription)darling_formatForNative:(const AudioStreamBasicDescription *)native;
- (BOOL)darling_reserveDelivery;
- (void)darling_finishDelivery;
@end

@interface AVCaptureAudioChannel (DarlingAudioCapture)
- (void)darling_setAverage:(float)average peak:(float)peak;
@end

struct DarlingAudioStream;
__attribute__((visibility("hidden")))
@interface DarlingAudioCaptureEngine : NSObject
{
@private
	struct DarlingAudioStream *_stream;
}
- (instancetype)initWithDevice:(AVCaptureDevice *)device connection:(AVCaptureConnection *)connection;
- (BOOL)start;
- (void)stop;
@end

#endif
