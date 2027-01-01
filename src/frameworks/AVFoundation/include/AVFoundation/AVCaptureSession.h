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

#include <Foundation/Foundation.h>
// As in Apple's SDK, where it comes through the capture input header.
#import <AVFoundation/AVCaptureDevice.h>
#import <AVFoundation/AVCaptureInput.h>
#import <AVFoundation/AVCaptureOutput.h>

extern NSString *const AVCaptureDeviceWasConnectedNotification;
extern NSString *const AVCaptureDeviceWasDisconnectedNotification;
extern NSString *const AVCaptureSessionDidStartRunningNotification;
extern NSString *const AVCaptureSessionDidStopRunningNotification;
extern NSString *const AVCaptureSessionErrorKey;
extern NSString *const AVCaptureSessionInterruptionReasonKey;
extern NSString *const AVCaptureSessionRuntimeErrorNotification;

extern const AVCaptureSessionPreset AVCaptureSessionPreset3840x2160;
extern const AVCaptureSessionPreset AVCaptureSessionPreset1920x1080;
extern const AVCaptureSessionPreset AVCaptureSessionPreset1280x720;
extern const AVCaptureSessionPreset AVCaptureSessionPreset960x540;
extern const AVCaptureSessionPreset AVCaptureSessionPreset640x480;
extern const AVCaptureSessionPreset AVCaptureSessionPreset352x288;
extern const AVCaptureSessionPreset AVCaptureSessionPreset320x240;
extern const AVCaptureSessionPreset AVCaptureSessionPresetiFrame1280x720;
extern const AVCaptureSessionPreset AVCaptureSessionPresetiFrame960x540;
extern const AVCaptureSessionPreset AVCaptureSessionPresetPhoto;
extern const AVCaptureSessionPreset AVCaptureSessionPresetHigh;
extern const AVCaptureSessionPreset AVCaptureSessionPresetInputPriority;
extern const AVCaptureSessionPreset AVCaptureSessionPresetLow;
extern const AVCaptureSessionPreset AVCaptureSessionPresetMedium;
extern NSNotificationName const AVCaptureSessionInterruptionEndedNotification API_AVAILABLE(macos(10.14));
extern NSNotificationName const AVCaptureSessionWasInterruptedNotification API_AVAILABLE(macos(10.14));

extern NSString *const AVCaptureSessionInterruptionSystemPressureStateKey;

@interface AVCaptureSession : NSObject

@property(nonatomic, readonly) NSArray<AVCaptureConnection *> * _Nonnull connections API_AVAILABLE(macos(10.15));

@property(nonatomic, readonly) NSArray<AVCaptureInput *> *inputs;
@property(nonatomic, readonly) NSArray<AVCaptureOutput *> *outputs;
@property(nonatomic, readonly, getter=isRunning) BOOL running;
@property(nonatomic, copy) AVCaptureSessionPreset sessionPreset;

@property(nonatomic) BOOL automaticallyConfiguresCaptureDeviceForWideColor API_AVAILABLE(macos(10.15), ios(10.0), macCatalyst(14.0), tvos(17.0)) API_UNAVAILABLE(visionos);
@property(nonatomic) BOOL usesApplicationAudioSession API_AVAILABLE(ios(7.0), macCatalyst(14.0), tvos(17.0), visionos(2.1)) API_UNAVAILABLE(macos);
@property(nonatomic) BOOL automaticallyConfiguresApplicationAudioSession API_AVAILABLE(ios(7.0), macCatalyst(14.0), tvos(17.0), visionos(2.1)) API_UNAVAILABLE(macos);

- (BOOL)canSetSessionPreset:(AVCaptureSessionPreset)preset;
- (BOOL)canAddInput:(AVCaptureInput *)input;
- (BOOL)canAddOutput:(AVCaptureOutput *)output;
- (void)addInput:(AVCaptureInput *)input;
- (void)addOutput:(AVCaptureOutput *)output;
- (void)addInputWithNoConnections:(AVCaptureInput *)input API_AVAILABLE(macos(10.15), ios(8.0), macCatalyst(14.0), tvos(17.0));
- (void)addOutputWithNoConnections:(AVCaptureOutput *)output API_AVAILABLE(macos(10.15), ios(8.0), macCatalyst(14.0), tvos(17.0));
- (BOOL)canAddConnection:(AVCaptureConnection *)connection API_AVAILABLE(macos(10.15), ios(8.0), macCatalyst(14.0), tvos(17.0));
- (void)addConnection:(AVCaptureConnection *)connection API_AVAILABLE(macos(10.15), ios(8.0), macCatalyst(14.0), tvos(17.0));
- (void)removeConnection:(AVCaptureConnection *)connection API_AVAILABLE(macos(10.15), ios(8.0), macCatalyst(14.0), tvos(17.0));
- (void)removeInput:(AVCaptureInput *)input;
- (void)removeOutput:(AVCaptureOutput *)output;

- (void)beginConfiguration;
- (void)commitConfiguration;
- (void)startRunning;
- (void)stopRunning;

@end
