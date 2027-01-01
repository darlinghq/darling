/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _ScreenCaptureKit_H_
#define _ScreenCaptureKit_H_

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreMedia/CMTime.h>
#import <CoreMedia/CMSampleBuffer.h>
#import <CoreMedia/CMSync.h>

extern NSString *const SCStreamErrorDomain;

typedef NS_ENUM(NSInteger, SCStreamError) {
	SCStreamErrorUserDeclined = -3801,
	SCStreamErrorFailedToStart = -3802,
	SCStreamErrorMissingEntitlements = -3803,
	SCStreamErrorAttemptToStopStreamState = -3808,
	SCStreamErrorAttemptToUpdateFilterState = -3809,
	SCStreamErrorAttemptToConfigState = -3810,
	SCStreamErrorInternalError = -3811,
	SCStreamErrorInvalidParameter = -3812,
	SCStreamErrorNoWindowList = -3813,
	SCStreamErrorNoDisplayList = -3814,
	SCStreamErrorNoCaptureSource = -3815,
	SCStreamErrorRemovingStream = -3816,
	SCStreamErrorUserStopped = -3817,
	SCStreamErrorFailedToStartAudioCapture = -3818,
	SCStreamErrorFailedToStopAudioCapture = -3819,
	SCStreamErrorFailedToStartMicrophoneCapture = -3820,
	SCStreamErrorSystemStoppedStream = -3821,
};

typedef NS_ENUM(NSInteger, SCStreamOutputType) {
	SCStreamOutputTypeScreen,
	SCStreamOutputTypeAudio,
	SCStreamOutputTypeMicrophone,
};

typedef NS_ENUM(NSInteger, SCShareableContentStyle) {
	SCShareableContentStyleNone,
	SCShareableContentStyleWindow,
	SCShareableContentStyleDisplay,
	SCShareableContentStyleApplication,
};

typedef NS_ENUM(NSInteger, SCStreamType) {
	SCStreamTypeWindow,
	SCStreamTypeDisplay,
};

typedef NS_ENUM(NSInteger, SCCaptureResolutionType) {
	SCCaptureResolutionAutomatic,
	SCCaptureResolutionBest,
	SCCaptureResolutionNominal,
};

typedef NS_ENUM(NSInteger, SCCaptureDynamicRange) {
	SCCaptureDynamicRangeSDR,
	SCCaptureDynamicRangeHDRLocalDisplay,
	SCCaptureDynamicRangeHDRCanonicalDisplay,
};

typedef NS_ENUM(NSInteger, SCFrameStatus) {
	SCFrameStatusComplete,
	SCFrameStatusIdle,
	SCFrameStatusBlank,
	SCFrameStatusSuspended,
	SCFrameStatusStarted,
	SCFrameStatusStopped,
};

typedef NSString *SCStreamFrameInfo;
extern SCStreamFrameInfo const SCStreamFrameInfoStatus;
extern SCStreamFrameInfo const SCStreamFrameInfoDisplayTime;
extern SCStreamFrameInfo const SCStreamFrameInfoScaleFactor;
extern SCStreamFrameInfo const SCStreamFrameInfoContentScale;
extern SCStreamFrameInfo const SCStreamFrameInfoContentRect;
extern SCStreamFrameInfo const SCStreamFrameInfoBoundingRect;
extern SCStreamFrameInfo const SCStreamFrameInfoScreenRect;
extern SCStreamFrameInfo const SCStreamFrameInfoDirtyRects;
extern SCStreamFrameInfo const SCStreamFrameInfoPresenterOverlayContentRect;

@interface SCRunningApplication : NSObject
@property (readonly) NSString *bundleIdentifier;
@property (readonly) NSString *applicationName;
@property (readonly) pid_t processID;
@end

@interface SCWindow : NSObject
@property (readonly) CGWindowID windowID;
@property (readonly) CGRect frame;
@property (readonly) NSString *title;
@property (readonly) NSInteger windowLayer;
@property (readonly) SCRunningApplication *owningApplication;
@property (readonly, getter=isOnScreen) BOOL onScreen;
@property (readonly, getter=isActive) BOOL active;
@end

@interface SCDisplay : NSObject
@property (readonly) CGDirectDisplayID displayID;
@property (readonly) NSInteger width;
@property (readonly) NSInteger height;
@property (readonly) CGRect frame;
@end

@interface SCShareableContent : NSObject
@property (readonly) NSArray<SCWindow *> *windows;
@property (readonly) NSArray<SCDisplay *> *displays;
@property (readonly) NSArray<SCRunningApplication *> *applications;
+ (void)getShareableContentWithCompletionHandler:(void (^)(SCShareableContent *content, NSError *error))completionHandler;
+ (void)getCurrentProcessShareableContentWithCompletionHandler:(void (^)(SCShareableContent *content, NSError *error))completionHandler;
+ (void)getShareableContentExcludingDesktopWindows:(BOOL)excludeDesktopWindows onScreenWindowsOnly:(BOOL)onScreenWindowsOnly completionHandler:(void (^)(SCShareableContent *content, NSError *error))completionHandler;
@end

@interface SCContentFilter : NSObject <NSCopying>
@property (readonly) CGRect contentRect;
@property (readonly) float pointPixelScale;
@property (readonly) SCShareableContentStyle style;
@property (readonly) SCStreamType streamType;
@property BOOL includeMenuBar;
@property (readonly) NSArray<SCRunningApplication *> *includedApplications;
@property (readonly) NSArray<SCDisplay *> *includedDisplays;
@property (readonly) NSArray<SCWindow *> *includedWindows;
@property BOOL cameraEnabled;
@property BOOL microphoneEnabled;
- (instancetype)initWithDesktopIndependentWindow:(SCWindow *)window;
- (instancetype)initWithDisplay:(SCDisplay *)display excludingWindows:(NSArray<SCWindow *> *)excluded;
- (instancetype)initWithDisplay:(SCDisplay *)display includingWindows:(NSArray<SCWindow *> *)included;
- (instancetype)initWithDisplay:(SCDisplay *)display includingApplications:(NSArray<SCRunningApplication *> *)applications exceptingWindows:(NSArray<SCWindow *> *)exceptingWindows;
- (instancetype)initWithDisplay:(SCDisplay *)display excludingApplications:(NSArray<SCRunningApplication *> *)applications exceptingWindows:(NSArray<SCWindow *> *)exceptingWindows;
@end

@interface SCStreamConfiguration : NSObject <NSCopying>
@property size_t width;
@property size_t height;
@property CMTime minimumFrameInterval;
@property OSType pixelFormat;
@property BOOL scalesToFit;
@property CGRect sourceRect;
@property CGRect destinationRect;
@property NSInteger queueDepth;
@property BOOL showsCursor;
@property BOOL capturesAudio;
@property NSInteger sampleRate;
@property NSInteger channelCount;
@property BOOL excludesCurrentProcessAudio;
@property (copy) NSString *streamName;
@property CGColorRef backgroundColor; // not retained: the stub never draws with it
@property CFStringRef colorSpaceName;
@property CFStringRef colorMatrix;
@property SCCaptureResolutionType captureResolution;
@property SCCaptureDynamicRange captureDynamicRange;
@property BOOL preservesAspectRatio;
@property BOOL shouldBeOpaque;
@property BOOL ignoreShadowsDisplay;
@property BOOL ignoreShadowsSingleWindow;
@property BOOL ignoreGlobalClipDisplay;
@property BOOL ignoreGlobalClipSingleWindow;
@property BOOL includeChildWindows;
@property BOOL captureMicrophone;
@property (copy) NSString *microphoneCaptureDeviceID;
@property BOOL showMouseClicks;
@end

@class SCStream;

@protocol SCStreamDelegate <NSObject>
@optional
- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error;
@end

@protocol SCStreamOutput <NSObject>
@optional
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer ofType:(SCStreamOutputType)type;
@end

@class SCRecordingOutput;

@protocol SCRecordingOutputDelegate <NSObject>
@optional
- (void)recordingOutputDidStartRecording:(SCRecordingOutput *)recordingOutput;
- (void)recordingOutput:(SCRecordingOutput *)recordingOutput didFailWithError:(NSError *)error;
- (void)recordingOutputDidFinishRecording:(SCRecordingOutput *)recordingOutput;
@end

@interface SCRecordingOutputConfiguration : NSObject
@property (copy) NSURL *outputURL;
@property (copy) NSString *videoCodecType;
@property (copy) NSString *outputFileType;
@end

@interface SCRecordingOutput : NSObject
- (instancetype)initWithConfiguration:(SCRecordingOutputConfiguration *)recordingOutputConfiguration delegate:(id<SCRecordingOutputDelegate>)delegate;
@end

@interface SCStream : NSObject
@property (readonly, getter=isCapturing) BOOL capturing;
@property (readonly) CMClockRef synchronizationClock;
- (instancetype)initWithFilter:(SCContentFilter *)contentFilter configuration:(SCStreamConfiguration *)streamConfig delegate:(id<SCStreamDelegate>)delegate;
- (BOOL)addStreamOutput:(id<SCStreamOutput>)output type:(SCStreamOutputType)type sampleHandlerQueue:(dispatch_queue_t)sampleHandlerQueue error:(NSError **)error;
- (BOOL)removeStreamOutput:(id<SCStreamOutput>)output type:(SCStreamOutputType)type error:(NSError **)error;
- (BOOL)addRecordingOutput:(SCRecordingOutput *)recordingOutput error:(NSError **)error;
- (BOOL)removeRecordingOutput:(SCRecordingOutput *)recordingOutput error:(NSError **)error;
- (void)updateConfiguration:(SCStreamConfiguration *)streamConfig completionHandler:(void (^)(NSError *error))completionHandler;
- (void)updateContentFilter:(SCContentFilter *)contentFilter completionHandler:(void (^)(NSError *error))completionHandler;
- (void)startCaptureWithCompletionHandler:(void (^)(NSError *error))completionHandler;
- (void)stopCaptureWithCompletionHandler:(void (^)(NSError *error))completionHandler;
@end

typedef NS_ENUM(NSInteger, SCScreenshotDisplayIntent) {
	SCScreenshotDisplayIntentCanonical,
	SCScreenshotDisplayIntentLocal,
};

typedef NS_ENUM(NSInteger, SCScreenshotDynamicRange) {
	SCScreenshotDynamicRangeSDR,
	SCScreenshotDynamicRangeHDR,
	SCScreenshotDynamicRangeBothSDRAndHDR,
};

@interface SCScreenshotConfiguration : NSObject
@property NSInteger width;
@property NSInteger height;
@property BOOL showsCursor;
@property CGRect sourceRect;
@property CGRect destinationRect;
@property BOOL ignoreShadows;
@property BOOL ignoreClipping;
@property BOOL includeChildWindows;
@property SCScreenshotDisplayIntent displayIntent;
@property SCScreenshotDynamicRange dynamicRange;
@property (retain) id contentType; // UTType
@property (retain) NSURL *fileURL;
@end

@interface SCScreenshotOutput : NSObject
@property (readonly) CGImageRef sdrImage;
@property (readonly) CGImageRef hdrImage;
@property (readonly) NSURL *fileURL;
@end

@interface SCScreenshotManager : NSObject
+ (void)captureImageWithFilter:(SCContentFilter *)contentFilter configuration:(SCStreamConfiguration *)config completionHandler:(void (^)(CGImageRef image, NSError *error))completionHandler;
+ (void)captureSampleBufferWithFilter:(SCContentFilter *)contentFilter configuration:(SCStreamConfiguration *)config completionHandler:(void (^)(CMSampleBufferRef sampleBuffer, NSError *error))completionHandler;
+ (void)captureImageInRect:(CGRect)rect completionHandler:(void (^)(CGImageRef image, NSError *error))completionHandler;
+ (void)captureScreenshotWithFilter:(SCContentFilter *)contentFilter configuration:(SCScreenshotConfiguration *)config completionHandler:(void (^)(id output, NSError *error))completionHandler;
+ (void)captureScreenshotWithRect:(CGRect)rect configuration:(SCScreenshotConfiguration *)config completionHandler:(void (^)(id output, NSError *error))completionHandler;
@end

typedef NS_OPTIONS(NSUInteger, SCContentSharingPickerMode) {
	SCContentSharingPickerModeSingleWindow = 1 << 0,
	SCContentSharingPickerModeMultipleWindows = 1 << 1,
	SCContentSharingPickerModeSingleApplication = 1 << 2,
	SCContentSharingPickerModeMultipleApplications = 1 << 3,
	SCContentSharingPickerModeSingleDisplay = 1 << 4,
};

NS_REFINED_FOR_SWIFT
@interface SCContentSharingPickerConfiguration : NSObject <NSCopying>
@property (nonatomic) SCContentSharingPickerMode allowedPickerModes;
@property (nonatomic, copy) NSArray<NSNumber *> *excludedWindowIDs;
@property (nonatomic, copy) NSArray<NSString *> *excludedBundleIDs;
@property (nonatomic) BOOL allowsChangingSelectedContent;
@end

@class SCContentSharingPicker;

@protocol SCContentSharingPickerObserver <NSObject>
- (void)contentSharingPicker:(SCContentSharingPicker *)picker didCancelForStream:(SCStream *)stream;
- (void)contentSharingPicker:(SCContentSharingPicker *)picker didUpdateWithFilter:(SCContentFilter *)filter forStream:(SCStream *)stream;
- (void)contentSharingPickerStartDidFailWithError:(NSError *)error;
@end

@interface SCContentSharingPicker : NSObject
@property (class, readonly, strong) SCContentSharingPicker *sharedPicker;
@property (nonatomic, copy) SCContentSharingPickerConfiguration *defaultConfiguration NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy) NSNumber *maximumStreamCount;
@property (nonatomic, getter=isActive) BOOL active;
- (void)addObserver:(id<SCContentSharingPickerObserver>)observer;
- (void)removeObserver:(id<SCContentSharingPickerObserver>)observer;
- (void)setConfiguration:(SCContentSharingPickerConfiguration *)pickerConfig forStream:(SCStream *)stream;
- (void)present;
- (void)presentPickerUsingContentStyle:(SCShareableContentStyle)contentStyle;
- (void)presentPickerForStream:(SCStream *)stream;
- (void)presentPickerForStream:(SCStream *)stream usingContentStyle:(SCShareableContentStyle)contentStyle;
@end

#endif
