/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

/* The iOS-facing umbrella.  UIKit here is a source-compatible surface built on
 * Darling's AppKit, not a port of Apple's framework: classes appear as they gain
 * an implementation (see src/frameworks/UIKit/README.md). */

#ifndef UIKIT_UIKIT_H
#define UIKIT_UIKIT_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

#import <UIKit/UIResponder.h>
#import <UIKit/UIApplication.h>
#import <UIKit/UIApplicationDelegate.h>
#import <UIKit/UIScreen.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIFont.h>
#import <UIKit/UIView.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIButton.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UIAlertController.h>
#import <UIKit/UIWindow.h>
#import <UIKit/UIWindowScene.h>
#import <UIKit/UIContentSizeCategory.h>
#import <UIKit/UIPasteboard.h>
#import <UIKit/UILabel.h>
#import <UIKit/UICollectionViewCompositionalLayout.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UIGraphicsContext.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIGraphicsImageContext.h>
#import <UIKit/UISceneConfiguration.h>
#import <UIKit/UIKeyboardNotifications.h>
#import <UIKit/UIDevice.h>

#endif /* UIKIT_UIKIT_H */
