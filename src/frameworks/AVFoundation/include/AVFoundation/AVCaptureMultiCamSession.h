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

#import <AVFoundation/AVCaptureSession.h>

NS_ASSUME_NONNULL_BEGIN

// A session for capturing from several cameras at once. Darling captures from one camera at a
// time, so multiCamSupported is NO, and the session takes what an AVCaptureSession takes.
API_AVAILABLE(macos(10.15))
@interface AVCaptureMultiCamSession : AVCaptureSession

@property (class, nonatomic, readonly, getter=isMultiCamSupported) BOOL multiCamSupported;
// The shares of the hardware and of the system pressure budget that the configuration uses.
@property (nonatomic, readonly) float hardwareCost;
@property (nonatomic, readonly) float systemPressureCost;

@end

NS_ASSUME_NONNULL_END
