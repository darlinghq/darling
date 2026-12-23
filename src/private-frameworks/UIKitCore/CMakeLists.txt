project(UIKitCore)

# The implementation behind the public UIKit umbrella of a Mac Catalyst process.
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
        src/UIGraphicsImageContext.m
        src/UISceneConfiguration.m
        src/UIResponder.m
        src/UIKeyboardNotifications.m
        src/UIDevice.m
        src/UIApplication.m
        src/UIScreen.m
        src/UIColor.m
        src/UIView.m
        src/UIAlertController.m
        src/UIControl.m
        src/UIButton.m
        src/UIViewController.m
        src/UIWindow.m
        src/UIWindowScene.m
        src/UILabel.m
        src/UIContentSizeCategory.m
        src/UIPasteboard.m
        src/UIKitPrivateNames.m
    DEPENDENCIES
        Foundation
        AppKit
        CoreFoundation
        CoreGraphics
        ImageIO
        objc
        system
)
target_include_directories(UIKitCore PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include src)
target_compile_options(UIKitCore PRIVATE -fobjc-arc)

# UIFont is implemented in AppKit and NSCollectionLayout* are re-exported by AppKit from CollectionViewCore.
reexport(UIKitCore AppKit ${CMAKE_BINARY_DIR}/src/external/cocotron/AppKit/AppKit)
