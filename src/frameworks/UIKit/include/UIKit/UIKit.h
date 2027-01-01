/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

/* The umbrella header of UIKit.  The classes are implemented in the private
 * UIKitCore framework, which UIKit re-exports (see
 * src/frameworks/UIKit/README.md); classes appear as they gain an
 * implementation. */

#ifndef UIKIT_UIKIT_H
#define UIKIT_UIKIT_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <AppKit/NSShadow.h>

#import <UIKit/UIKitDefines.h>
#import <UIKit/UIResponder.h>
#import <UIKit/UIEvent.h>
#import <UIKit/UITouch.h>
#import <UIKit/UIKey.h>
#import <UIKit/UIPress.h>
#import <UIKit/UIPressesEvent.h>
#import <UIKit/NSDataAsset.h>
#import <UIKit/NSText.h>
#import <UIKit/UIApplication.h>
#import <UIKit/UIApplicationDelegate.h>
#import <UIKit/UIScreen.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIFont.h>
#import <UIKit/UIView.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIButton.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UINavigationController.h>
#import <UIKit/UIImageView.h>
#import <UIKit/UIStackView.h>
#import <UIKit/UIAlertController.h>
#import <UIKit/UIWindow.h>
#import <UIKit/UIScene.h>
#import <UIKit/UIWindowScene.h>
#import <UIKit/UIContentSizeCategory.h>
#import <UIKit/UIPasteboard.h>
#import <UIKit/UILabel.h>
#import <UIKit/UICollectionViewCompositionalLayout.h>
#import <UIKit/UIDiffableDataSource.h>
#import <UIKit/UIListContent.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UIGraphicsContext.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIGraphicsImageContext.h>
#import <UIKit/UIGraphicsImageRenderer.h>
#import <UIKit/UISceneConfiguration.h>
#import <UIKit/UIKeyboardNotifications.h>
#import <UIKit/UIDevice.h>
#import <UIKit/UIViewPropertyAnimator.h>
#import <UIKit/UIViewControllerTransitioning.h>
#import <UIKit/UIPresentationController.h>
#import <UIKit/UIBars.h>
#import <UIKit/UIContainerControllers.h>
#import <UIKit/UIKeyboardLayoutGuide.h>
#import <UIKit/UIStateRestoration.h>
#import <UIKit/UIUserActivity.h>
#import <UIKit/UIFocus.h>
#import <UIKit/UIApplicationShortcutItem.h>
#import <UIKit/UIUserNotificationSettings.h>
#import <UIKit/UIApplicationServices.h>
#import <UIKit/UISceneRequests.h>
#import <UIKit/UICoordinateSpace.h>
#import <UIKit/UIFeedbackGenerator.h>
#import <UIKit/UILocalizedIndexedCollation.h>
#import <UIKit/NSStringDrawing.h>
#import <UIKit/UIFontTextStyle.h>
#import <UIKit/UITextInputTraits.h>
#import <UIKit/UITextInput.h>
#import <UIKit/UITextInputSupport.h>
#import <UIKit/UITextInteraction.h>
#import <UIKit/UITextSelectionDisplayInteraction.h>
#import <UIKit/UIFindInteraction.h>
#import <UIKit/UITextItem.h>
#import <UIKit/UITextExtras.h>
#import <UIKit/UIFontDescriptorNames.h>
#import <UIKit/UITextField.h>
#import <UIKit/UITextView.h>
#import <UIKit/UISearchBar.h>
#import <UIKit/UITraitCollection.h>
#import <UIKit/UITraits.h>
#import <UIKit/UIColorSystem.h>
#import <UIKit/UIBezierPath.h>
#import <UIKit/UIImageSymbolConfiguration.h>
#import <UIKit/UIVisualEffectView.h>
#import <UIKit/UIAppearance.h>
#import <UIKit/UISwitch.h>
#import <UIKit/UISlider.h>
#import <UIKit/UIStepper.h>
#import <UIKit/UISegmentedControl.h>
#import <UIKit/UIProgressView.h>
#import <UIKit/UIActivityIndicatorView.h>
#import <UIKit/UIPageControl.h>
#import <UIKit/UIPickerView.h>
#import <UIKit/UIDatePicker.h>
#import <UIKit/UIScrollView.h>
#import <UIKit/NSIndexPath+UIKitAdditions.h>
#import <UIKit/UITableView.h>
#import <UIKit/UICollectionView.h>
#import <UIKit/UIDocument.h>
#import <UIKit/UIDocumentPicker.h>
#import <UIKit/UIActivity.h>
#import <UIKit/UIDocumentBrowserViewController.h>
#import <UIKit/UIDocumentInteractionController.h>
#import <UIKit/UIPrinting.h>
#import <UIKit/UIGraphicsPDFRenderer.h>
#import <UIKit/UIImagePickerController.h>
#import <UIKit/UIPickerControllers.h>
#import <UIKit/UISearchController.h>
#import <UIKit/UISearchDisplayController.h>
#import <UIKit/UIViewControllerTransition.h>
#import <UIKit/UIUpdateLink.h>
#import <UIKit/UISystemControllers.h>
#import <UIKit/UIDocumentAdditions.h>
#import <UIKit/UIDocumentBrowserAction.h>
#import <UIKit/UIDocumentLegacy.h>

/* Input, menus and interactions. */
#import <UIKit/UIGestureRecognizer.h>
#import <UIKit/UITapGestureRecognizer.h>
#import <UIKit/UILongPressGestureRecognizer.h>
#import <UIKit/UIPanGestureRecognizer.h>
#import <UIKit/UIPinchGestureRecognizer.h>
#import <UIKit/UIRotationGestureRecognizer.h>
#import <UIKit/UISwipeGestureRecognizer.h>
#import <UIKit/UIHoverGestureRecognizer.h>
#import <UIKit/UIMenuElement.h>
#import <UIKit/UIMenu.h>
#import <UIKit/UIAction.h>
#import <UIKit/UICommand.h>
#import <UIKit/UIKeyCommand.h>
#import <UIKit/UIDeferredMenuElement.h>
#import <UIKit/UIMenuBuilder.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIPointerInteraction.h>
#import <UIKit/UIContextMenuInteraction.h>
#import <UIKit/UIDragItem.h>
#import <UIKit/UIDragDropSession.h>
#import <UIKit/UIDragInteraction.h>
#import <UIKit/UIDropInteraction.h>
#import <UIKit/UIScreenEdgePanGestureRecognizer.h>
#import <UIKit/UIToolTipInteraction.h>
#import <UIKit/UIMenuController.h>
#import <UIKit/UIEditMenuInteraction.h>
#import <UIKit/UITargetedPreview.h>
#import <UIKit/UIPreviewInteraction.h>
#import <UIKit/UILargeContentViewerInteraction.h>
#import <UIKit/NSLayoutConstraint.h>
#import <UIKit/UILayoutGuide.h>
#import <UIKit/UIViewLayout.h>
#import <UIKit/UIViewLayoutRegion.h>
#import <UIKit/UIViewPropertyAnimator.h>
#import <UIKit/UIViewControllerTransitioning.h>
#import <UIKit/UIPresentationController.h>
#import <UIKit/UIBars.h>
#import <UIKit/UIContainerControllers.h>
#import <UIKit/UIDynamics.h>
#import <UIKit/UIMotionEffect.h>
#import <UIKit/NSStringDrawing.h>
#import <UIKit/UIFontTextStyle.h>
#import <UIKit/UITextInputTraits.h>
#import <UIKit/UITextInput.h>
#import <UIKit/UITextField.h>
#import <UIKit/UITextView.h>
#import <UIKit/UISearchBar.h>
#import <UIKit/UIAccessibilityConstants.h>
#import <UIKit/UIAccessibility.h>
#import <UIKit/UIAccessibilityContainer.h>
#import <UIKit/UIAccessibilityIdentification.h>
#import <UIKit/UIAccessibilityElement.h>
#import <UIKit/UIAccessibilityCustomAction.h>
#import <UIKit/UIAccessibilityCustomRotor.h>
#import <UIKit/UIAccessibilityLocationDescriptor.h>
#import <UIKit/UIAccessibilityAdditions.h>
#import <UIKit/UILargeContentViewer.h>
#import <UIKit/NSLayoutConstraint.h>
#import <UIKit/UILayoutGuide.h>
#import <UIKit/UIViewLayout.h>
#import <UIKit/UIViewLayoutRegion.h>
#import <UIKit/UINibDeclarations.h>
#import <UIKit/UINibLoading.h>
#import <UIKit/UINib.h>
#import <UIKit/UIStoryboard.h>
#import <UIKit/UIStoryboardSegue.h>
#import <UIKit/UIAccelerometer.h>
#import <UIKit/UIBandSelectionInteraction.h>
#import <UIKit/UIBarCommon.h>
#import <UIKit/UIBehavioralStyle.h>
#import <UIKit/UICalendarViewDecoration.h>
#import <UIKit/UIConfigurationColorTransformer.h>
#import <UIKit/UIViewConfigurationState.h>
#import <UIKit/UICellAccessory.h>
#import <UIKit/UIListSeparatorConfiguration.h>
#import <UIKit/UICollectionLayoutList.h>
#import <UIKit/NSDiffableDataSourceSectionSnapshot.h>
#import <UIKit/UITableViewDragAndDrop.h>
#import <UIKit/UICollectionViewDragAndDrop.h>
#import <UIKit/UIConfigurationState.h>
#import <UIKit/UIContextMenuConfiguration.h>
#import <UIKit/UIDataDetectors.h>
#import <UIKit/UIDragSession.h>
#import <UIKit/UIFontDescriptor.h>
#import <UIKit/UIGraphicsRendererSubclass.h>
#import <UIKit/UIIndirectScribbleInteraction.h>
#import <UIKit/UIInputView.h>
#import <UIKit/UIInterface.h>
#import <UIKit/UILetterformAwareAdjusting.h>
#import <UIKit/UIMenuSystem.h>
#import <UIKit/UIPasteControl.h>
#import <UIKit/UIPointerAccessory.h>
#import <UIKit/UIPointerLockState.h>
#import <UIKit/UIPointerStyle.h>
#import <UIKit/UISpringLoadedInteraction.h>
#import <UIKit/UIStringDrawing.h>
#import <UIKit/UISymbolEffectCompletion.h>
#import <UIKit/UIVibrancyEffect.h>
#import <UIKit/UIWebView.h>
#import <UIKit/UIGeometryAdditions.h>
#import <UIKit/UIImageReader.h>
#import <UIKit/UIEventAttribution.h>
#import <UIKit/UIScreenshotService.h>
#import <UIKit/UICalendarView.h>
#import <UIKit/UIKitMemberAdditions.h>
#import <UIKit/UIKitLegacyAdditions.h>
#import <UIKit/UISceneAdditions.h>
#import <UIKit/UIUserNotificationActions.h>
#import <UIKit/UILocalNotification.h>
#import <UIKit/NSItemProvider+UIKitAdditions.h>
#import <UIKit/UIPasteConfiguration.h>
#import <UIKit/NSTouchBar+UIKitAdditions.h>
#import <UIKit/NSToolbar+UIKitAdditions.h>

#import <UIKit/UISwiftSupport.h>
#import <UIKit/UIViewControllerAdditions.h>
#import <UIKit/UIAlertView.h>
#import <UIKit/UIPresentationAdditions.h>
#import <UIKit/UITextFormattingViewControllerConfiguration.h>
#import <UIKit/UITextFormattingViewController.h>
#import <UIKit/UIBarsAdditions.h>
#import <UIKit/UITab.h>
#import <UIKit/UIViewExtras.h>
#import <UIKit/UIShapes.h>
#import <UIKit/UIImageExtras.h>
#import <UIKit/UIColorExtras.h>
#import <UIKit/UIControlExtras.h>
#import <UIKit/UIButtonConfiguration.h>
#import <UIKit/UIContentUnavailable.h>
#import <UIKit/UIVisualExtras.h>

/* Input, menus and interactions. */

#import <UIKit/UIKitRemainder.h>

#endif /* UIKIT_UIKIT_H */
