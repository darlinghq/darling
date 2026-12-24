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
#ifndef UIKIT_UISTORYBOARD_H
#define UIKIT_UISTORYBOARD_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIViewController;

typedef NSString *UIStoryboardName;
typedef NSString *UIStoryboardViewControllerIdentifier;

/* Creates the controller of a scene from the coder of its archive, usually
 * with a custom initializer that calls initWithCoder:.  Returning nil makes
 * the storyboard create the controller itself. */
typedef __kindof UIViewController *_Nullable (^UIStoryboardViewControllerCreator)(NSCoder *coder);

/* A compiled storyboard (a .storyboardc bundle) in a bundle. */
@interface UIStoryboard : NSObject

+ (UIStoryboard *)storyboardWithName:(NSString *)name bundle:(nullable NSBundle *)storyboardBundleOrNil;

- (nullable __kindof UIViewController *)instantiateInitialViewController;
- (nullable __kindof UIViewController *)instantiateInitialViewControllerWithCreator:
	(nullable NS_NOESCAPE UIStoryboardViewControllerCreator)block;
- (__kindof UIViewController *)instantiateViewControllerWithIdentifier:(NSString *)identifier;
- (__kindof UIViewController *)instantiateViewControllerWithIdentifier:(NSString *)identifier
                                                               creator:(nullable NS_NOESCAPE UIStoryboardViewControllerCreator)block;

@end

NS_ASSUME_NONNULL_END

#endif
