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

#ifndef __LSQUARANTINE__
#define __LSQUARANTINE__

#include <CoreFoundation/CoreFoundation.h>

extern CFStringRef const kLSQuarantineAgentBundleIdentifierKey;
extern CFStringRef const kLSQuarantineAgentNameKey;
extern CFStringRef const kLSQuarantineDataURLKey;
extern CFStringRef const kLSQuarantineOriginURLKey;
extern CFStringRef const kLSQuarantineTimeStampKey;
extern CFStringRef const kLSQuarantineTypeKey;
extern CFStringRef const kLSQuarantineTypeOtherDownload;
extern CFStringRef const kLSQuarantineTypeWebDownload;
extern CFStringRef const kLSQuarantineTypeEmailAttachment;
extern CFStringRef const kLSQuarantineTypeInstantMessageAttachment;
extern CFStringRef const kLSQuarantineTypeCalendarEventAttachment;
extern CFStringRef const kLSQuarantineTypeOtherAttachment;

#endif // __LSQUARANTINE__
