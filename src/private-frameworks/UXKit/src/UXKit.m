// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(UXBarItem)
DARLING_STUB_SUBCLASS(UXBarButtonItem, UXBarItem)
DARLING_STUB_CLASS_OF(UXCollectionReusableView, NSView)
DARLING_STUB_CLASS_OF(UXCollectionView, NSScrollView)
DARLING_STUB_SUBCLASS(UXCollectionViewCell, UXCollectionReusableView)
DARLING_STUB_CLASS_OF(UXCollectionViewFilePromiseProvider, NSFilePromiseProvider)
DARLING_STUB_CLASS(UXCollectionViewIndexPathsSet)
DARLING_STUB_CLASS_OF(UXCollectionViewLayoutAccessibility, NSAccessibilityElement)
DARLING_STUB_CLASS(UXCollectionViewLayout)
DARLING_STUB_CLASS(UXCollectionViewLayoutAttributes)
DARLING_STUB_CLASS_OF(UXCollectionViewLayoutSectionAccessibility, NSAccessibilityElement)
DARLING_STUB_SUBCLASS(UXCollectionViewMutableIndexPathsSet, UXCollectionViewIndexPathsSet)
DARLING_STUB_CLASS(UXCollectionViewUpdateItem)
DARLING_STUB_CLASS(UXDestinationAuxiliaryStore)
DARLING_STUB_CLASS_OF(UXView, NSView)
DARLING_STUB_SUBCLASS(UXImageView, UXView)
DARLING_STUB_SUBCLASS(UXLabel, UXView)
DARLING_STUB_CLASS_OF(UXViewController, NSViewController)
DARLING_STUB_SUBCLASS(UXCollectionViewController, UXViewController)
DARLING_STUB_SUBCLASS(UXNavigationController, UXViewController)
DARLING_STUB_SUBCLASS(UXPopoverController, UXViewController)
DARLING_STUB_CLASS_OF(UXSourceController, NSSplitViewController)
DARLING_STUB_SUBCLASS(UXTabBarController, UXViewController)
DARLING_STUB_SUBCLASS(UXTabBarItem, UXBarItem)
DARLING_STUB_CLASS(UXTabBarItemSegment)
DARLING_STUB_CLASS_OF(UXWindowController, NSWindowController)
DARLING_STUB_SUBCLASS(_UXContentUnavailableView, UXView)

EXPORT NSString *const UXCollectionElementKindSectionHeader = @"UXCollectionViewElementKindSectionHeader";
EXPORT NSString *const UXCollectionViewElementKindSectionFooter = @"UXCollectionViewElementKindSectionFooter";
EXPORT NSString *const UXCollectionViewElementKindSectionHeader = @"UXCollectionViewElementKindSectionHeader";
EXPORT NSString *const UXSourceControllerForceSelectionKey = @"UXSourceControllerForceSelection";
EXPORT NSString *const UXSourceControllerSenderIdentifierKey = @"UXSourceControllerSenderIdentifier";
EXPORT NSString *const UXSourceControllerSkipDestinationRemovalKey = @"UXSourceControllerSkipDestinationRemovalKey";
EXPORT NSString *const UXTransitionContextFromViewControllerKey = @"UXTransitionContextFromViewController";
EXPORT NSString *const UXTransitionContextToViewControllerKey = @"UXTransitionContextToViewController";
EXPORT NSString *const UXWindowToolbarCenteredItemIdentifier = @"UXWindowToolbarCenteredItem";

// GUESS: the type, from the name
EXPORT const NSEdgeInsets UXEdgeInsetsZero = { 0, 0, 0, 0 };

// GUESS: macOS asks the destinations for more than isEqual:, but not for what is known here.
EXPORT BOOL UXNavigationDestinationIsEqualToDestination(id a, id b)
{
	return a == b || [a isEqual:b];
}
