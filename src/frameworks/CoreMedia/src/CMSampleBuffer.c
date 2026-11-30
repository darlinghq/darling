/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#include <CoreMedia/CMSampleBuffer.h>

const CMSampleTimingInfo kCMTimingInfoInvalid = {
    .duration = { .value = 0, .timescale = 0, .flags = 0, .epoch = 0 },
    .presentationTimeStamp = { .value = 0, .timescale = 0, .flags = 0, .epoch = 0 },
    .decodeTimeStamp = { .value = 0, .timescale = 0, .flags = 0, .epoch = 0 },
};

const CFStringRef kCMSampleAttachmentKey_DisplayImmediately = CFSTR("DisplayImmediately");
const CFStringRef kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding = CFSTR("ResetDecoderBeforeDecoding");
const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtStart = CFSTR("TrimDurationAtStart");
