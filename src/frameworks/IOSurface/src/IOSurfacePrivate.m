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

#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>

// Private shared-event classes. GUESS: NSObject superclass and empty placeholder
// interface; unimplemented selectors fail loud via the ObjC runtime.
@interface IOSurfaceSharedEvent : NSObject
@end

@implementation IOSurfaceSharedEvent
@end

@interface IOSurfaceSharedEventListener : NSObject
@end

@implementation IOSurfaceSharedEventListener
@end

// Private functions with no public documentation (Rung 6); calls fail loud instead
// of returning invented values.
#define IOSURFACE_FAIL_LOUD(name) \
	__attribute__((visibility("default"))) void name(void) \
	{ \
		fprintf(stderr, "IOSurface: " #name " is not implemented\n"); \
		abort(); \
	}

IOSURFACE_FAIL_LOUD(IOSurfaceGetProtectionOptions)
IOSURFACE_FAIL_LOUD(IOSurfaceGetYCbCrMatrix)
IOSURFACE_FAIL_LOUD(IOSurfaceSetOwnership)
