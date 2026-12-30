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

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

// Private MediaToolbox notification and option keys. GUESS: self-named CFStrings,
// not observed on macOS; nothing in Darling reads them yet.
__attribute__((visibility("default"))) const CFStringRef kFigDataChannelResourceNotification_StateDidChange =
	CFSTR("kFigDataChannelResourceNotification_StateDidChange");
__attribute__((visibility("default"))) const CFStringRef kFigVideoReceiverChannelSpecificSettingsKey_VideoTrackMatrix =
	CFSTR("kFigVideoReceiverChannelSpecificSettingsKey_VideoTrackMatrix");
__attribute__((visibility("default"))) const CFStringRef kFigVideoReceiverSamplingOptionKey_DoNotConsume =
	CFSTR("kFigVideoReceiverSamplingOptionKey_DoNotConsume");

// Private MediaToolbox functions not yet implemented (Rung 6; FigVideoTargetCreateWithVideoReceiverEndpointID
// is declared in WebKit OSS MediaToolboxSPI.h); calls fail loud instead of returning invented values.
#define MT_FAIL_LOUD(name) \
	__attribute__((visibility("default"))) void name(void) \
	{ \
		fprintf(stderr, "MediaToolbox: " #name " is not implemented\n"); \
		abort(); \
	}

MT_FAIL_LOUD(FigDataChannelGroupAddDataChannelWithFigTags)
MT_FAIL_LOUD(FigDataChannelGroupCreate)
MT_FAIL_LOUD(FigDataChannelGroupCreateForUseCase)
MT_FAIL_LOUD(FigDataChannelGroupGetCountOfDataChannels)
MT_FAIL_LOUD(FigDataChannelGroupGetDataChannelByIndex)
MT_FAIL_LOUD(FigVideoReceiverCreate)
MT_FAIL_LOUD(FigVideoTargetCreateWithVideoReceiverEndpointID)
