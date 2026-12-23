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

typedef NSString * AVOutputSettingsPreset;

extern AVOutputSettingsPreset const AVOutputSettingsPreset1280x720 API_AVAILABLE(macos(10.9));
extern AVOutputSettingsPreset const AVOutputSettingsPreset1920x1080 API_AVAILABLE(macos(10.9));
extern AVOutputSettingsPreset const AVOutputSettingsPreset3840x2160 API_AVAILABLE(macos(10.10));
extern AVOutputSettingsPreset const AVOutputSettingsPreset640x480 API_AVAILABLE(macos(10.9));
extern AVOutputSettingsPreset const AVOutputSettingsPreset960x540 API_AVAILABLE(macos(10.9));
extern AVOutputSettingsPreset const AVOutputSettingsPresetHEVC1920x1080 API_AVAILABLE(macos(10.13));
extern AVOutputSettingsPreset const AVOutputSettingsPresetHEVC1920x1080WithAlpha API_AVAILABLE(macos(10.15));
extern AVOutputSettingsPreset const AVOutputSettingsPresetHEVC3840x2160 API_AVAILABLE(macos(10.13));
extern AVOutputSettingsPreset const AVOutputSettingsPresetHEVC3840x2160WithAlpha API_AVAILABLE(macos(10.15));
extern AVOutputSettingsPreset const AVOutputSettingsPresetHEVC4320x2160 API_AVAILABLE(macos(26.0));
extern AVOutputSettingsPreset const AVOutputSettingsPresetHEVC7680x4320 API_AVAILABLE(macos(12.1));
extern AVOutputSettingsPreset const AVOutputSettingsPresetMVHEVC1440x1440 API_AVAILABLE(macos(14.0));
extern AVOutputSettingsPreset const AVOutputSettingsPresetMVHEVC4320x4320 API_AVAILABLE(macos(26.0));
extern AVOutputSettingsPreset const AVOutputSettingsPresetMVHEVC7680x7680 API_AVAILABLE(macos(26.0));
extern AVOutputSettingsPreset const AVOutputSettingsPresetMVHEVC960x960 API_AVAILABLE(macos(14.0));

@interface AVOutputSettingsAssistant : NSObject

@end
