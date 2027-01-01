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
#include <dispatch/dispatch.h>
#include <CoreMedia/CMSampleBuffer.h>
#import <AVFoundation/AVCaptureOutput.h>
#import <AVFoundation/AVCaptureConnection.h>
#import <AVFoundation/AVMediaFormat.h>

@protocol AVCaptureAudioDataOutputSampleBufferDelegate <NSObject>
@optional
- (void)captureOutput:(AVCaptureOutput *)output didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer fromConnection:(AVCaptureConnection *)connection;
@end

@interface AVCaptureAudioDataOutput : AVCaptureOutput

- (void)setSampleBufferDelegate:(id<AVCaptureAudioDataOutputSampleBufferDelegate>)sampleBufferDelegate queue:(dispatch_queue_t)sampleBufferDelegateQueue;

@property(nonatomic, assign, readonly) id<AVCaptureAudioDataOutputSampleBufferDelegate> sampleBufferDelegate;
@property(nonatomic, readonly) dispatch_queue_t sampleBufferDelegateQueue;
@property(nonatomic, copy, nullable) NSDictionary<NSString *, id> *audioSettings;
- (nullable NSDictionary<NSString *, id> *)recommendedAudioSettingsForAssetWriterWithOutputFileType:(AVFileType _Nonnull)outputFileType API_AVAILABLE(macos(10.9));

@end
