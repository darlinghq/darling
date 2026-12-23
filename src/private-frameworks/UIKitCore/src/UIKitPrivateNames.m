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
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

// Private classes and functions of UIKit that applications and tools bind by name. Their behaviour is not
// established: the classes are empty, and the functions do nothing or return nothing.

@interface UIKeyboardInputModeController : NSObject
@end

@implementation UIKeyboardInputModeController
@end

@interface UIKeyboardPreferencesController : NSObject
@end

@implementation UIKeyboardPreferencesController
@end

@interface UIStatusBarServer : NSObject
@end

@implementation UIStatusBarServer
@end

// Stub: the initialisation of UIKit's process state has nothing to set up here.
void UIApplicationInitialize(void)
{
}

// Stub: the identifier of an input mode for keyboard layouts is not established; nil means there is none.
NSString *UIKeyboardInputModeGetIdentifierWithKeyboardLayouts(NSArray *layouts, ...)
{
    return nil;
}
