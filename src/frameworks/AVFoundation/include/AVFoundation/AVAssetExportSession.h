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

extern NSString *const AVAssetExportPresetHighestQuality;
extern NSString *const AVAssetExportPresetMediumQuality;
extern NSString *const AVAssetExportPresetLowQuality;
extern NSString *const AVAssetExportPresetAppleM4A;
extern NSString *const AVAssetExportPresetAppleM4V720pHD;
extern NSString *const AVAssetExportPresetAVCHD;
extern NSString *const AVAssetExportPresetPassthrough;
extern NSString * const AVAssetExportPreset1280x720 API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPreset1920x1080 API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPreset3840x2160 API_AVAILABLE(macos(10.10));
extern NSString * const AVAssetExportPreset640x480 API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPreset960x540 API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleM4V1080pHD API_AVAILABLE(macos(10.8));
extern NSString * const AVAssetExportPresetAppleM4V480pSD API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleM4VAppleTV API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleM4VCellular API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleM4VWiFi API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleM4ViPod API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleProRes422LPCM API_AVAILABLE(macos(10.7));
extern NSString * const AVAssetExportPresetAppleProRes4444LPCM API_AVAILABLE(macos(10.15));
extern NSString * const AVAssetExportPresetHEVC1920x1080 API_AVAILABLE(macos(10.13));
extern NSString * const AVAssetExportPresetHEVC1920x1080WithAlpha API_AVAILABLE(macos(10.15));
extern NSString * const AVAssetExportPresetHEVC3840x2160 API_AVAILABLE(macos(10.13));
extern NSString * const AVAssetExportPresetHEVC3840x2160WithAlpha API_AVAILABLE(macos(10.15));
extern NSString * const AVAssetExportPresetHEVC4320x2160 API_AVAILABLE(macos(26.0));
extern NSString * const AVAssetExportPresetHEVC7680x4320 API_AVAILABLE(macos(12.1));
extern NSString * const AVAssetExportPresetHEVCHighestQuality API_AVAILABLE(macos(10.13));
extern NSString * const AVAssetExportPresetHEVCHighestQualityWithAlpha API_AVAILABLE(macos(10.15));
extern NSString * const AVAssetExportPresetMVHEVC1440x1440 API_AVAILABLE(macos(14.0));
extern NSString * const AVAssetExportPresetMVHEVC4320x4320 API_AVAILABLE(macos(26.0));
extern NSString * const AVAssetExportPresetMVHEVC7680x7680 API_AVAILABLE(macos(26.0));
extern NSString * const AVAssetExportPresetMVHEVC960x960 API_AVAILABLE(macos(14.0));

@interface AVAssetExportSession : NSObject

@end
