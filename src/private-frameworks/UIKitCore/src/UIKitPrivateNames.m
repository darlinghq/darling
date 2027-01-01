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
// established: the classes have only the methods that applications need, and the functions do nothing or return nothing.

@interface UIKeyboardInputModeController : NSObject
@end

@implementation UIKeyboardInputModeController
// News needs an object here. Test: tests/src/uikit_private_methods.m
+ (instancetype)sharedInputModeController
{
    static UIKeyboardInputModeController *controller;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ controller = [[UIKeyboardInputModeController alloc] init]; });
    return controller;
}

// The input modes without their keyboard layouts: en_US, not en_US@sw=QWERTY;hw=Automatic. Checked with English only.
// macOS also adds the region to a language without one (en gives en_US); this does not.
- (NSArray<NSString *> *)normalizedEnabledInputModeIdentifiers
{
    NSMutableArray<NSString *> *identifiers = [NSMutableArray array];
    for (UITextInputMode *mode in [UITextInputMode activeInputModes])
        [identifiers addObject:[mode.primaryLanguage stringByReplacingOccurrencesOfString:@"-" withString:@"_"]];
    return identifiers;
}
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

// Constants that applications bind by name.  Their values were read on macOS 26.7.3; the types of the numbers are
// inferred from the bytes and the names.  Nothing here posts the notifications yet.
NSString *const _UIActivityItemsConfigurationInteractionServicesMenu = @"servicesMenu";
NSString *const _UIActivityItemsConfigurationInteractionShare = @"share";
NSString *const _UIApplicationDeactivationReasonUserInfoKey = @"_UIApplicationDeactivationReasonUserInfoKey";
NSString *const _UIApplicationDidRemoveDeactivationReasonNotification = @"_UIApplicationDidRemoveDeactivationReasonNotification";
NSString *const UIApplicationSuspendedNotification = @"UIApplicationSuspendedNotification";
NSString *const _UIApplicationWillAddDeactivationReasonNotification = @"_UIApplicationWillAddDeactivationReasonNotification";
NSString *const _UIApplicationWillReopenNotification = @"_UIApplicationWillReopenNotification";
NSString *const _UICollectionViewListLayoutElementKindSectionFooter = @"UICollectionViewListLayoutElementKindSectionFooter";
NSString *const _UICollectionViewListLayoutElementKindSectionHeader = @"UICollectionViewListLayoutElementKindSectionHeader";
NSString *const _UIImagePickerControllerUserDidRejectItemNotification = @"_UIImagePickerControllerUserDidRejectItem";
NSString *const UIKeyboardPrivateWillHideNotification = @"UIKeyboardPrivateWillHideNotification";
NSString *const UIKeyboardPrivateWillShowNotification = @"UIKeyboardPrivateWillShowNotification";
NSString *const UIKeyboardRenderDidFinishNotification = @"UIKeyboardRenderDidFinishNotification";
NSString *const UIPresentationControllerDismissalTransitionDidEndCompletedKey = @"UIPresentationControllerDismissalTransitionDidEndCompletedKey";
NSString *const UIPresentationControllerDismissalTransitionDidEndNotification = @"UIPresentationControllerDismissalTransitionDidEndNotification";
NSString *const UIPresentationControllerDismissalTransitionWillBeginNotification = @"UIPresentationControllerDismissalTransitionWillBeginNotification";
NSString *const UIPresentationControllerPresentationTransitionDidEndCompletedKey = @"UIPresentationControllerPresentationTransitionDidEndCompletedKey";
NSString *const UIPresentationControllerPresentationTransitionDidEndNotification = @"UIPresentationControllerPresentationTransitionDidEndNotification";
NSString *const UIPresentationControllerPresentationTransitionWillBeginNotification = @"UIPresentationControllerPresentationTransitionWillBeginNotification";
NSString *const _UISBHSMainHostWindowDidEndLiveResizeNotification = @"_UISBHSMainHostWindowDidEndLiveResizeNotification";
NSString *const _UISBHSMainHostWindowDidStartLiveResizeNotification = @"_UISBHSMainHostWindowDidStartLiveResizeNotification";
NSString *const _UISceneConnectionOptionsSourceApplicationKey = @"_UISceneConnectionOptionsSourceApplicationKey";
NSString *const _UISceneDidCompleteSystemSnapshotSequence = @"UISceneDidCompleteSystemSnapshotSequence";
NSString *const _UISceneWillBeginSystemSnapshotSequence = @"UISceneWillBeginSystemSnapshotSequence";
NSString *const _UIScrollViewDidEndDeceleratingNotification = @"_UIScrollViewDidEndDeceleratingNotification";
NSString *const UITextFormattingViewControllerBlockquoteComponentKey = @"UITextFormattingViewControllerBlockquoteComponent";
NSString *const _UITextViewportLayoutControllerDidLayoutNotification = @"_UITextViewportLayoutControllerDidLayout";
NSString *const _UIUHASMainHostWindowDidBecomeFrontmostNotification = @"_UIUHASMainHostWindowDidBecomeFrontmostNotification";
NSString *const _UIUHASMainHostWindowDidBecomeOccludedNotification = @"_UIUHASMainHostWindowDidBecomeOccludedNotification";
NSString *const _UIUHASMainHostWindowDidBecomeVisibleNotification = @"_UIUHASMainHostWindowDidBecomeVisibleNotification";
NSString *const _UIUHASMainHostWindowDidLoseFrontmostNotification = @"_UIUHASMainHostWindowDidLoseFrontmostNotification";
NSString *const UIWindowDidRotateNotification = @"UIWindowDidRotateNotification";
NSString *const _UIWindowSceneDidBecomeVisibleNotification = @"_UIWindowSceneDidBecomeVisibleNotification";
NSString *const _UIWindowSceneDidBeginLiveResizeNotification = @"UIWindowSceneDidBeginLiveResizeNotification";
NSString *const _UIWindowSceneDidEndLiveResizeNotification = @"UIWindowSceneDidEndLiveResizeNotification";
NSString *const _UIWindowSceneSessionRoleCarPlay = @"UIWindowSceneSessionRoleCarPlay";
NSString *const _UIWindowSceneSessionTypeCoverSheet = @"UIWindowSceneSessionTypeCoverSheet";
NSString *const kUINSUserActivityInternalType = @"com.apple.uikit.useractivity";

const CGFloat UICellAccessoryStandardDimensionDisclosure = -1000;
const CGFloat UIHUDWindowLevel = 2200;
const CGFloat UIScrollTestParametersLengthAutomatic = CGFLOAT_MAX;
const CGFloat _UICollectionViewListLayoutSectionAutomaticDimension = CGFLOAT_MAX;
const NSInteger UIImageSymbolSizeMedium = 2;
const NSInteger UINavigationItemSearchBarPlacementInlineCenterPreferred = 3;
const float UITableViewDefaultRowHeight = 52;
const UIEdgeInsets UIEdgeInsetsNull = {INFINITY, INFINITY, INFINITY, INFINITY};
const NSDirectionalEdgeInsets _UICollectionViewListSectionSeparatorInsetHidden = {0, -1000, 0, -1000};
const CGFloat UIRectCornerRadiiZero[4] = {0, 0, 0, 0};
