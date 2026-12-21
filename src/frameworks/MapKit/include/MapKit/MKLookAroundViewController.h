/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _MKLookAroundViewController_H_
#define _MKLookAroundViewController_H_

#import <Foundation/Foundation.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIViewController.h>
#else
#import <AppKit/NSViewController.h>
#import <AppKit/NSNibLoading.h>
#endif

NS_ASSUME_NONNULL_BEGIN

@class MKLookAroundScene;
@class MKPointOfInterestFilter;

@protocol MKLookAroundViewControllerDelegate;

typedef NS_ENUM(NSInteger, MKLookAroundBadgePosition) {
    MKLookAroundBadgePositionTopLeading = 0,
    MKLookAroundBadgePositionTopTrailing,
    MKLookAroundBadgePositionBottomTrailing,
};

#if TARGET_OS_IPHONE
@interface MKLookAroundViewController : UIViewController <NSSecureCoding, NSCoding>
#else
@interface MKLookAroundViewController : NSViewController <NSSecureCoding, NSCoding>
#endif
{
@private
    id _delegate;
    MKLookAroundScene *_scene;
    BOOL _navigationEnabled;
    BOOL _showsRoadLabels;
    MKPointOfInterestFilter *_pointOfInterestFilter;
    MKLookAroundBadgePosition _badgePosition;
}

- (instancetype)initWithScene:(MKLookAroundScene *)scene NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;

@property (nonatomic, weak, nullable) IBOutlet id <MKLookAroundViewControllerDelegate> delegate;

@property (nonatomic, copy, nullable) MKLookAroundScene *scene;

// Defaults to YES
@property (nonatomic, assign, getter=isNavigationEnabled) BOOL navigationEnabled;

// Defaults to YES
@property (nonatomic, assign) BOOL showsRoadLabels;

@property (nonatomic, copy, nullable) MKPointOfInterestFilter *pointOfInterestFilter;

// Defaults to MKLookAroundBadgePositionTopLeading
@property (nonatomic, assign) MKLookAroundBadgePosition badgePosition;

@end

@protocol MKLookAroundViewControllerDelegate <NSObject>

@optional
- (void)lookAroundViewControllerWillUpdateScene:(MKLookAroundViewController *)viewController;
- (void)lookAroundViewControllerDidUpdateScene:(MKLookAroundViewController *)viewController;

- (void)lookAroundViewControllerWillPresentFullScreen:(MKLookAroundViewController *)viewController;
- (void)lookAroundViewControllerDidPresentFullScreen:(MKLookAroundViewController *)viewController;
- (void)lookAroundViewControllerWillDismissFullScreen:(MKLookAroundViewController *)viewController;
- (void)lookAroundViewControllerDidDismissFullScreen:(MKLookAroundViewController *)viewController;

@end

NS_ASSUME_NONNULL_END

#endif
