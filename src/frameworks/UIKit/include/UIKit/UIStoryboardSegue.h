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
#ifndef UIKIT_UISTORYBOARDSEGUE_H
#define UIKIT_UISTORYBOARDSEGUE_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

@class UIStoryboard;

/* A transition from one view controller to another.  Subclasses override
 * -perform; the storyboard creates one before -prepareForSegue:sender:. */
@interface UIStoryboardSegue : NSObject

+ (instancetype)segueWithIdentifier:(nullable NSString *)identifier
                             source:(UIViewController *)source
                        destination:(UIViewController *)destination
                     performHandler:(void (^)(void))performHandler;

- (instancetype)initWithIdentifier:(nullable NSString *)identifier
                            source:(UIViewController *)source
                       destination:(UIViewController *)destination NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@property (nullable, nonatomic, readonly) NSString *identifier;
@property (nonatomic, readonly) __kindof UIViewController *sourceViewController;
@property (nonatomic, readonly) __kindof UIViewController *destinationViewController;

- (void)perform;

@end

/* What an unwind segue starts from: passed to the containers that are asked
 * which of their children may be the destination. */
@interface UIStoryboardUnwindSegueSource : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) UIViewController *sourceViewController;
@property (nonatomic, readonly) SEL unwindAction;
@property (nullable, nonatomic, readonly) id sender;
@end

@class UIPopoverController;

/* The segue of the popover controller era. */
__attribute__((visibility("default")))
@interface UIStoryboardPopoverSegue : UIStoryboardSegue
@property (nonatomic, strong, readonly) UIPopoverController *popoverController;
@end

@interface UIViewController (UIStoryboardSegueSupport)

/* The storyboard the controller was instantiated from, nil otherwise. */
@property (nullable, nonatomic, readonly, strong) UIStoryboard *storyboard;

/* Raises NSInvalidArgumentException when the controller's storyboard scene
 * has no segue with this identifier. */
- (void)performSegueWithIdentifier:(NSString *)identifier sender:(nullable id)sender;
- (BOOL)shouldPerformSegueWithIdentifier:(NSString *)identifier sender:(nullable id)sender;
- (void)prepareForSegue:(UIStoryboardSegue *)segue sender:(nullable id)sender;

- (BOOL)canPerformUnwindSegueAction:(SEL)action fromViewController:(UIViewController *)fromViewController
                             sender:(nullable id)sender;
- (BOOL)canPerformUnwindSegueAction:(SEL)action fromViewController:(UIViewController *)fromViewController
                         withSender:(id)sender;
- (NSArray<UIViewController *> *)allowedChildViewControllersForUnwindingFromSource:(UIStoryboardUnwindSegueSource *)source;
- (nullable UIViewController *)childViewControllerContainingSegueSource:(UIStoryboardUnwindSegueSource *)source;
- (nullable UIViewController *)viewControllerForUnwindSegueAction:(SEL)action
                                               fromViewController:(UIViewController *)fromViewController
                                                       withSender:(nullable id)sender;
- (void)unwindForSegue:(UIStoryboardSegue *)unwindSegue towardsViewController:(UIViewController *)subsequentVC;
- (nullable UIStoryboardSegue *)segueForUnwindingToViewController:(UIViewController *)toViewController
                                               fromViewController:(UIViewController *)fromViewController
                                                       identifier:(nullable NSString *)identifier;

@end

NS_ASSUME_NONNULL_END

#endif
