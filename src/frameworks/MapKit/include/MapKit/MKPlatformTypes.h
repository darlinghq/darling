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
#ifndef _MKPlatformTypes_H_
#define _MKPlatformTypes_H_

#import <Foundation/Foundation.h>

// The view classes stand on AppKit in the macOS framework and on UIKit in the Mac Catalyst one. The Catalyst framework is
// built for macOS too, so its build defines MAPKIT_UIKIT.
#if TARGET_OS_IPHONE || MAPKIT_UIKIT
#import <UIKit/UIKit.h>
#define MKPlatformView UIView
#define MKPlatformViewController UIViewController
#define MKPlatformImage UIImage
#define MKPlatformColor UIColor
#else
#import <AppKit/NSColor.h>
#import <AppKit/NSImage.h>
#import <AppKit/NSNibLoading.h>
#import <AppKit/NSView.h>
#import <AppKit/NSViewController.h>
#define MKPlatformView NSView
#define MKPlatformViewController NSViewController
#define MKPlatformImage NSImage
#define MKPlatformColor NSColor
#endif

#endif
