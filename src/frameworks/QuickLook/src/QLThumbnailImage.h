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

// Between QuickLook and QuickLookThumbnailing.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuickLook/QuickLook.h>

@class UTType;

CF_EXTERN_C_BEGIN

// An image of at most size times scale pixels, or NULL. Without a type, that of the file's name counts. The content
// rectangle is that of the content in an icon, and empty without icon mode.
CGImageRef _DarlingQLThumbnailCreate(NSURL *url, UTType *type, CGSize size, double scale, BOOL isIcon, CGRect *contentRect);

CF_EXTERN_C_END
