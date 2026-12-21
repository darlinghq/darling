project(UIKit)

remove_sdk_framework(UIKit)
generate_sdk_framework(UIKit VERSION A HEADER "include/UIKit")

# UIKit exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(UIKit
    IOSSUPPORT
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
target_include_directories(UIKit PRIVATE include src)
target_compile_options(UIKit PRIVATE -fobjc-arc)

# UIFont is implemented in AppKit and NSCollectionLayout* are re-exported by AppKit from CollectionViewCore.
reexport(UIKit AppKit ${CMAKE_BINARY_DIR}/src/external/cocotron/AppKit/AppKit)
