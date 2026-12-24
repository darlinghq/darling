project(UIKitCore)

# The implementation behind the public UIKit umbrella of a Mac Catalyst
# process.  As on macOS, UIKitCore re-exports UIFoundation and
# CollectionViewCore and reaches the native application, windows, input,
# displays and pasteboard through UIKitMacHelper.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(UIKitCore
    IOSSUPPORT
    PRIVATE
    CURRENT_VERSION
    VERSION A
    SOURCES
        src/UIGeometry.m
        src/UIGraphicsContext.m
        src/UIImage.m
        src/UIImageLoading.m
        src/UIGraphicsImageContext.m
        src/UIGraphicsImageRenderer.m
        src/UISceneConfiguration.m
        src/UIResponder.m
        src/UIEvent.m
        src/UIKeyboardNotifications.m
        src/UIDevice.m
        src/UIApplication.m
        src/UIScene.m
        src/UIScreen.m
        src/UIColor.m
        src/UIView.m
        src/UIView+AutoLayout.m
        src/UILayoutGuide.m
        src/UIAlertController.m
        src/UIControl.m
        src/UIButton.m
        src/UIViewController.m
        src/UINavigationController.m
        src/UIWindow.m
        src/UIWindowScene.m
        src/UILabel.m
        src/UIStackView.m
        src/UIContentSizeCategory.m
        src/UIPasteboard.m
        src/UIKitPrivateNames.m
        src/UIViewAnimation.m
        src/UIViewPropertyAnimator.m
        src/UITransitionCoordinator.m
        src/UIPresentationController.m
        src/UIViewControllerPresentation.m
        src/UIBarItems.m
        src/UIBars.m
        src/UIViewControllerItems.m
        src/UITabBarController.m
        src/UISplitViewController.m
        src/UIPageViewController.m
        src/UIFontTextStyle.m
        src/UITextInputTraits.m
        src/UITextEditor.m
        src/UITextField.m
        src/UITextView.m
        src/UISearchBar.m
        src/UITraitCollection.m
        src/UIColorSystem.m
        src/UIBezierPath.m
        src/UIImageSymbolConfiguration.m
        src/UIVisualEffectView.m
        src/UIAppearance.m
        src/UISwitch.m
        src/UISlider.m
        src/UIStepper.m
        src/UISegmentedControl.m
        src/UIProgressView.m
        src/UIActivityIndicatorView.m
        src/UIPageControl.m
        src/UIPickerView.m
        src/UIDatePicker.m
        src/UIGestureRecognizer.m
        src/UIGestureRecognizerKinds.m
        src/UIMenu.m
        src/UIMenuSystem.m
        src/UIInteraction.m
        src/UIDragAndDrop.m
        src/UIEditMenus.m
        src/UIInteractionExtras.m
        src/UIScrollView.m
        src/NSIndexPath+UIKitAdditions.m
        src/UITableView.m
        src/UICollectionViewLayout.m
        src/UICollectionView.m
        src/UICollectionViewCompositionalLayout.m
        src/UIDiffableDataSource.m
        src/UIListContent.m
        src/UIViewAnimation.m
        src/UIViewPropertyAnimator.m
        src/UITransitionCoordinator.m
        src/UIPresentationController.m
        src/UIViewControllerPresentation.m
        src/UIBarItems.m
        src/UIBars.m
        src/UIViewControllerItems.m
        src/UITabBarController.m
        src/UISplitViewController.m
        src/UIPageViewController.m
        src/UIDynamicAnimator.m
        src/UIDynamicBehaviors.m
        src/UIFieldBehavior.m
        src/UIMotionEffect.m
        src/UIFontTextStyle.m
        src/UITextInputTraits.m
        src/UITextEditor.m
        src/UITextField.m
        src/UITextView.m
        src/UISearchBar.m
        src/UIAccessibilityConstants.m
        src/UIAccessibility.m
        src/UIAccessibilityElements.m
        src/UIAccessibilityControls.m
        src/UIAccessibilityBridge.m
        src/UILargeContentViewer.m
        src/UIKeyboardLayoutGuide.m
        src/UIStateRestoration.m
        src/UIUserActivity.m
        src/UIFocus.m
        src/UIApplicationShortcutItem.m
        src/UIUserNotificationSettings.m
        src/UIApplication+Services.m
        src/UIScene+Requests.m
        src/UIWindowScene+Geometry.m
        src/UIView+CoordinateSpace.m
        src/UIScreen+Display.m
        src/UIDevice+State.m
        src/UIFeedbackGenerator.m
        src/UILocalizedIndexedCollation.m
        src/UIGraphicsPDFRenderer.m
        src/UIScrollView.m
        src/UIPanelPresentation.m
        src/UIDocument.m
        src/UIManagedDocument.m
        src/UIDocumentPickerViewController.m
        src/UIDocumentViewController.m
        src/UIImagePickerController.m
        src/UIColorPicker.m
        src/UIFontPicker.m
        src/UISearchController.m
        src/UISystemControllers.m
        src/UIActivityItemsConfiguration.m
        src/UIGraphicsPDFRenderer.m
        src/UIGeometryKeyedCoding.m
        src/UINib.m
        src/UINibArchiveClasses.m
        src/UIKitNibDecoding.m
        src/UIStoryboard.m
        src/UIStoryboardArchiveClasses.m
        src/UIViewController+Storyboard.m
        src/UIApplicationStoryboard.m
        src/UIKitAdditionalConstants.m
        src/UIGeometryAdditions.m
        src/UIGraphicsAdditions.m
        src/UIConfigurationColorTransformer.m
        src/UIEventButtonMask.m
    DEPENDENCIES
        UIKitMacHelper
        AppKit
        CoreAutoLayout
        QuartzCore
        CoreText
        CoreGraphics
        ImageIO
        IOKit
        UniformTypeIdentifiers
        Foundation
        CoreFoundation
        objc
        system
)
target_include_directories(UIKitCore PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitMacHelper/include
    ${CMAKE_SOURCE_DIR}/src/external/cocotron/CoreAutoLayout
    src)
target_compile_options(UIKitCore PRIVATE -fobjc-arc)

reexport(UIKitCore UIFoundation ${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/UIFoundation)
reexport(UIKitCore CollectionViewCore ${CMAKE_BINARY_DIR}/src/external/cocotron/CollectionViewCore/CollectionViewCore)
# UIFont and UIFontDescriptor are defined by UIFoundation on macOS; Darling
# still implements them in AppKit, so UIKitCore re-exports AppKit until they
# move down to UIFoundation.
reexport(UIKitCore AppKit ${CMAKE_BINARY_DIR}/src/external/cocotron/AppKit/AppKit)

if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftFoundation)
	include(swift/uikit-swift.cmake)
endif()
