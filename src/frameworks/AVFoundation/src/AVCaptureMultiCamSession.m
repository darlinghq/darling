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

#import <AVFoundation/AVCaptureMultiCamSession.h>

@implementation AVCaptureMultiCamSession

+ (BOOL)isMultiCamSupported
{
	return NO;
}

// The only preset of a multi-camera session is the input priority one, which leaves the format of
// each camera as it is (documented; the default and the exception match macOS 26.7.3).
- (instancetype)init
{
	if ((self = [super init]))
		[super setSessionPreset: AVCaptureSessionPresetInputPriority];
	return self;
}

- (BOOL)canSetSessionPreset:(AVCaptureSessionPreset)preset
{
	return [preset isEqualToString: AVCaptureSessionPresetInputPriority];
}

- (void)setSessionPreset:(AVCaptureSessionPreset)preset
{
	if (![self canSetSessionPreset: preset])
		[NSException raise: NSInvalidArgumentException format: @"unsupported session preset %@", preset];
	[super setSessionPreset: preset];
}

- (float)hardwareCost
{
	return 0;
}

- (float)systemPressureCost
{
	return 0;
}

@end
