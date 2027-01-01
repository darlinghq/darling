# UIKit

## Layering

As on macOS (load commands and export tables of macOS 27.3's binaries, read with
`dyld_info`), the work is split over three frameworks:

- `UIKit.framework` (`/System/iOSSupport/System/Library/Frameworks`) holds the public
  headers and no code; it re-exports UIKitCore.
- `UIKitCore.framework` (`/System/iOSSupport/System/Library/PrivateFrameworks`,
  `src/private-frameworks/UIKitCore`) implements the classes and functions. It re-exports
  UIFoundation and CollectionViewCore and draws through QuartzCore, CoreText, CoreGraphics
  and ImageIO.
- `UIKitMacHelper.framework` (`/System/Library/PrivateFrameworks`,
  `src/private-frameworks/UIKitMacHelper`) is the AppKit side: the native application and
  its lifecycle, native windows that host a UIKit layer tree, mouse and keyboard input,
  displays and pasteboards. UIKitCore uses no AppKit class directly.

On macOS UIFont and UIFontDescriptor are exported by UIFoundation. Darling still implements
them in AppKit, so UIKitCore re-exports AppKit as well until they move down.

A UIView is a UIResponder whose geometry and content are its CALayer's (the view is the
layer's delegate). A UIWindowScene owns one native window; its visible UIWindows are
sublayers of that window's root layer, ordered by window level. Mouse input becomes
UITouch/UIEvent touches (primary button only), keys become UIPress/UIPressesEvent with a
UIKey, delivered through `-[UIApplication sendEvent:]` and `-[UIWindow sendEvent:]`.

## Compositional layout values and UIFont

The `NSCollectionLayoutDimension`, `NSCollectionLayoutSize`,
`NSCollectionLayoutSpacing` and `NSCollectionLayoutEdgeSpacing` classes live in
`CollectionViewCore` (re-exported by `AppKit`), and `UIFont` lives in `AppKit`.
UIKit forwards `<UIKit/UICollectionViewCompositionalLayout.h>` to
`<AppKit/NSCollectionViewCompositionalLayout.h>` and `<UIKit/UIFont.h>` to
`<AppKit/UIFont.h>`, and UIKitCore re-exports `AppKit` so UIKit and AppKit share a single
header and runtime definition without duplicate Objective-C class collisions.

`tests/src/uikit_layout_values.m` looks these classes up at run time and loads
the installed UIKit from its iOSSupport path, so without UIKit it fails at the
missing classes instead of at link time. It uses synthetic values only.
`tests/src/uikit_hello_window.m` is an iOS-shaped application (delegate, window,
view controller, label) that needs a display.

The framework is installed under /System/iOSSupport and is built for the 64-bit
architectures only.
No private UIKit contracts or guessed constant values are supplied.

The Objective-C getters on `NSCollectionLayoutSpacing` are `isFixedSpacing` and
`isFlexibleSpacing`, the names Apple documents for Objective-C (`isFixed` and
`isFlexible` are the Swift spellings and must not be added as selectors).

## Geometry

`NSStringFromCGSize` delegates to Foundation's `NSStringFromSize`, reusing the BSD
Chameleon wrapper (`LICENSE.Chameleon`, notice retained in `UIGeometry.m`). The
specification is rung 3, Apple's public
[NSStringFromCGSize](https://developer.apple.com/documentation/uikit/nsstringfromcgsize)
documentation: width and height in an unlocalized comma-separated brace pair.
`NSStringFromCGPoint`, `NSStringFromCGRect` and the `CG*FromString` parsers use the same
Foundation formats; `NSStringFromCGRect` and `NSStringFromCGPoint` output was compared with a
Mac Catalyst process on macOS 27.3.

`tests/src/uikit_geometry.m` is a guest program that loads UIKit from its installed
iOSSupport path and prints PASS or FAIL.

`UIEdgeInsets`, `UIOffset`, their `Zero` constants and the Make, EqualTo and
`UIEdgeInsetsInsetRect` functions follow Apple's public documentation (rung 3). The
documentation elides the struct bodies; the field order follows the Make-function
parameter order and matches Foundation's private copy. `UIEdgeInsetsInsetRect` does not
clamp negative sizes and equality is exact `CGFloat` comparison (rung 6, a local choice).
String conversion helpers are not provided because the format is not stated in the pages
read.

## Graphics context stack

`UIGraphicsPushContext`, `UIGraphicsPopContext` and `UIGraphicsGetCurrentContext` keep a
stack of `CGContextRef`s in each thread's `NSThread` dictionary, so threads do not share a
stack; UIKit drawing never goes through an AppKit graphics context. The specification is rung 3 (Apple's documentation of the three functions: balanced
context stacks, a nil default, callable from any thread); the bridge reuses the BSD Chameleon
`UIGraphics.m` (notice in `LICENSE.Chameleon`), except its global stack. A NULL push and an
unmatched pop raise `NSInvalidArgumentException`: a local rung 6 policy, not an observed
Apple contract.

## UIImage

`UIImage` is an immutable value over a retained `CGImage`, with scale, orientation and an
orientation-aware point size, and `UIImagePNGRepresentation` encodes through ImageIO.
Specification: rung 3, Apple's `UIImage` documentation (the `CGImage` and
`CGImage:scale:orientation:` initializers, `size`, `scale`, `imageOrientation`, `pngData`);
BSD Chameleon `UIImage` and `UIImageRep` portions are reused with their notices. Rung 2: the
tracked CoreGraphics and ImageIO sources and the Onyx2D PNG encoder.

PNG output is bounded to up-oriented, straight-alpha, 8-bit RGBA with 32-bit big-endian
pixels, because the existing encoder writes source bytes without unpremultiplying. Other
layouts, and any orientation other than up, return nil. Finite positive scale, a known
orientation and rejection of bare `init` are local rung 6 policies. Asset and file loading,
pixel transforms and drawing are not implemented.

## Bitmap image contexts

`UIGraphicsBeginImageContextWithOptions`, `UIGraphicsGetImageFromCurrentImageContext` and
`UIGraphicsEndImageContext` sit on the context stack and `UIImage` above. Specification: rung 3,
Apple's documentation of the three functions; bitmap creation, CTM and snapshot structure follow
the BSD Chameleon `UIGraphics.m` (notice in `LICENSE.Chameleon`) without its global image stack
or its main-screen scale fallback; rung 2, the tracked CoreGraphics bitmap context sources.
Scale 0 maps to `[UIScreen mainScreen].scale`. Fractional pixel sizes round up, and ending an
image context while another context is pushed above it raises: both are local rung 6 choices.
A snapshot is host-order premultiplied ARGB, so `UIImagePNGRepresentation` of it returns nil.

## UISceneConfiguration

`UISceneConfiguration` (name, role, scene class, delegate class, copy) and the
`UIWindowSceneSessionRoleApplication` constant. Specification: rung 3, Apple's
`UISceneConfiguration` documentation and the `UIApplicationSceneManifest` Info.plist role
keys, which fix the application role string. The other two `UIWindowSceneSessionRole*`
constants are not defined: no public specification of their values was found, and a symbol
name is not evidence of a value. A nil role raises `NSInvalidArgumentException` (documented
policy); storyboard configuration is omitted. No scenes, sessions or delegates are created.
## UIResponder resign and action queries

`UIResponder` gains `canResignFirstResponder` (YES by default) and
`canPerformAction:withSender:`, which answers YES when the class implements the
action and otherwise asks `nextResponder` with the sender unchanged. It never
invokes the action. Adapted from the Chameleon UIResponder (BSD); clean-room
rung 3, Apple public documentation of `UIResponder`.

There is one first responder per process. A view outside a visible window gets the focus when it comes into one. The chain is view, its view controller (for a
controller's root view), superview, ..., window, window scene, application, and the
application delegate when that is a plain UIResponder. The default touch and press handlers
pass events to the next responder.

## UIColor CGColor bridge

`UIColor` keeps its RGBA storage and gains `initWithRed:`, `initWithWhite:`,
`initWithCGColor:`, `+colorWithCGColor:`, `-CGColor`, `getRed:green:blue:alpha:`,
`getWhite:alpha:` and `NSCopying` (adapted from the Chameleon UIColor, BSD
notice retained; clean-room rung 3, Apple public documentation of `UIColor`).

Policy choices (rung 6, Apple behavior not observed): `-CGColor` is created on
first use as a generic RGB or gray color and is owned by the `UIColor`;
`getWhite:alpha:` succeeds only for colors made with a white value, while
`getRed:green:blue:alpha:` always succeeds (gray reads back as equal components);
`colorWithCGColor:` raises `NSInvalidArgumentException` for NULL and for color
models other than RGB and monochrome, and does not preserve the source color space.

## Keyboard notification names

The six documented keyboard notification constants (`UIKeyboardWillShowNotification`,
`DidShow`, `WillHide`, `DidHide`, `WillChangeFrame`, `DidChangeFrame`) are exported.
Nothing posts them: UIKit here has no keyboard, so no producer exists and none is
faked. Specification: the public UIKit headers and documentation, which give the names and the
`NSNotificationName` type. The string values equal the symbol names, as observed on a Mac Catalyst
process on macOS 26.7.3 (pinned by `tests/src/uikit_keyboard_notifications.m`; Chameleon `UIWindow.m`
uses the same strings, BSD notice in `LICENSE.Chameleon`). The userInfo key constants and the
private `UIKeyboardRenderDidFinishNotification` are exported too; nothing posts the latter.

## UIDevice

`currentDevice`, `name`, `systemVersion`, `model`, `localizedModel`, `systemName`,
`userInterfaceIdiom` and `UIUserInterfaceIdiom`, `orientation`, `isMultitaskingSupported`, the
device-orientation notification members, `UIDeviceOrientation` and
`UIDeviceOrientationDidChangeNotification`. Specification: the public UIKit documentation and
headers. Skeleton and the orientation enum order come from Chameleon `UIDevice` (BSD,
`LICENSE.Chameleon`). The values are what a Mac Catalyst process observes on macOS 26.7.3
(black-box observation, pinned by `tests/src/uikit_device.m`):

- `name`, `model` and `localizedModel` are "iPad", `systemName` is "iPadOS" and the idiom is
  Pad (1); the host name is never returned.
- `systemVersion` is the host OS version as "major.minor" (26.7.3 reads 26.7).
- `orientation` is Unknown (no sensor). `begin`/`endGeneratingDeviceOrientationNotifications`
  nest and an unmatched end is ignored; nothing posts the notification.
- `isMultitaskingSupported` is YES.
- `UIDeviceOrientationDidChangeNotification` equals its symbol name.

Not implemented, so a call fails with an unrecognized selector instead of returning an
invented value: `identifierForVendor` and the battery and proximity members.


## Swift API

As on macOS, the Swift half of UIKit is part of UIKitCore under the Swift module name `UIKit`, and
`/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib` only re-exports UIKit (observed with
`dyld_info` on macOS 27.3: that library has no code, and the Swift symbols are exported by UIKitCore).
The sources are in `src/private-frameworks/UIKitCore/swift` and are built when a Swift toolchain was
found. It has the `AttributedString` attribute scope, `IndexPath` row/item/section, window level and
layout priority arithmetic, content size category comparisons, configuration transformers, view corner
configurations and layout regions, the `@main` entry of an application delegate, traits and trait
change registration, cell content, background, state and button configurations, cell accessories and
registrations, list layouts, diffable data sources and snapshots, menu and command initializers,
pointer effects, sheet detents and zoom transitions, the property wrappers
`UIView.Invalidating` and `UIViewController.ViewLoading`, and a few smaller additions. The Objective-C
names Swift does not use are hidden with `include/UIKit/UIKit.apinotes`; the classes the Swift half
needs from Objective-C are in `include/UIKit/UISwiftSupport.h`.

Much of this is state only: symbol effects, pointer shapes, zoom transitions, bar minimization and the
focus system do nothing visible, and diffable data sources reload the whole view without animation.

Specification: Apple's public UIKit documentation and the declarations of the SDK's UIKit Swift
interface. Tests: `tests/src/uikit_swift_overlay.swift`, `tests/src/uikit_swift_configurations.swift`,
`tests/src/uikit_swift_property_wrappers.swift`.
