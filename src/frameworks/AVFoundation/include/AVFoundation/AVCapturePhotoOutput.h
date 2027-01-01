/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <AVFoundation/AVCaptureDevice.h>
#import <AVFoundation/AVCaptureOutput.h>

NS_ASSUME_NONNULL_BEGIN

// Darling takes no still photos through this output: it offers no flash mode and no pixel format,
// as macOS does for an output that no video source feeds.
@interface AVCapturePhotoOutput : AVCaptureOutput

@property (nonatomic, readonly) NSArray<NSNumber *> *supportedFlashModes NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *availablePhotoPixelFormatTypes NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *availableRawPhotoPixelFormatTypes NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END
