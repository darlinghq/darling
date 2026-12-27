/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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
#include <QuickLook/QuickLook.h>

const CFStringRef kQLThumbnailOptionIconModeKey = CFSTR("IconMode");
const CFStringRef kQLThumbnailOptionScaleFactorKey = CFSTR("QLThumbnailOptionScaleFactor");

/* Values observed via black-box macOS 26.1 arm64 probe (X54). */
const CFStringRef QLSeamlessOpeningDisplayStateScreenFrameKey = CFSTR("DisplayStateScreenFrame");
const CFStringRef QLSeamlessOpeningDisplayStateScrollKey = CFSTR("DisplayStateScroll");
/* GUESS: not documented, so each value is the name of the constant. */
const CFStringRef QLSeamlessOpeningDisplayStateContentsEDRStrengthKey = CFSTR("QLSeamlessOpeningDisplayStateContentsEDRStrengthKey");
const CFStringRef QLSeamlessOpeningDisplayStatePageKey = CFSTR("QLSeamlessOpeningDisplayStatePageKey");
const CFStringRef QLSeamlessOpeningDisplayStatePasswordKey = CFSTR("QLSeamlessOpeningDisplayStatePasswordKey");
/* Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26. */
const CFStringRef QLSeamlessOpeningDisplayStateTimeKey = CFSTR("DisplayStateTime");

// Values read back from the exported constants on macOS 10.14.4.
const CFStringRef kQLPreviewPropertyAttachmentDataKey = CFSTR("AttachmentData");
const CFStringRef kQLPreviewPropertyAttachmentsKey = CFSTR("Attachments");
const CFStringRef kQLPreviewPropertyHeightKey = CFSTR("Height");
const CFStringRef kQLPreviewPropertyMIMETypeKey = CFSTR("MimeType");
const CFStringRef kQLPreviewPropertyTextEncodingNameKey = CFSTR("TextEncoding");
const CFStringRef kQLPreviewPropertyWidthKey = CFSTR("Width");
