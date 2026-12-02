# UIKit compositional layout values

This first component implements documented layout dimension, size, spacing and
edge-spacing factories and getters, including NSCopying. These objects describe
layout inputs. No collection view renderer or application/window lifecycle is
implemented by this component.

Specification: Apple public documentation (clean-room rung 3):

- https://developer.apple.com/documentation/uikit/nscollectionlayoutdimension?language=objc
- https://developer.apple.com/documentation/uikit/nscollectionlayoutsize?language=objc
- https://developer.apple.com/documentation/uikit/nscollectionlayoutspacing?language=objc
- https://developer.apple.com/documentation/uikit/nscollectionlayoutedgespacing?language=objc

Darling rejects nonfinite layout values, negative dimensions, missing size
dimensions, incorrectly typed edges, and bare init/new. This validation is a
conservative boundary policy (rung 6); Apple's exact invalid-input behavior has
not been observed. Finite negative spacing remains representable. Newer uniform
sibling dimensions and layout items/groups/sections are not implemented here.

`tests/src/uikit_layout_values.m` looks the classes up at run time and loads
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

NSCollectionLayout* are also class names in AppKit on macOS 10.15 and later. If
Darling's AppKit ever defines them, the two definitions must be merged rather
than loaded side by side.

## Geometry

`NSStringFromCGSize` delegates to Foundation's `NSStringFromSize`, reusing the BSD
Chameleon wrapper (`LICENSE.Chameleon`, notice retained in `UIGeometry.m`). The
specification is rung 3, Apple's public
[NSStringFromCGSize](https://developer.apple.com/documentation/uikit/nsstringfromcgsize)
documentation: width and height in an unlocalized comma-separated brace pair.
`CGSizeFromString` is not provided yet.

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

`UIGraphicsPushContext`, `UIGraphicsPopContext` and `UIGraphicsGetCurrentContext` bridge
to the AppKit `NSGraphicsContext` implementation. Saved contexts live in each thread's
`NSThread` dictionary, with a sentinel for a previous nil context, so threads do not share a
stack. The specification is rung 3 (Apple's documentation of the three functions: balanced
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

`resignFirstResponder` does not consult `canResignFirstResponder`, and there is
no view-chain `nextResponder`: `UIView` here is an `NSView`, not a `UIResponder`.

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
faked. Specification, rung 3: the DocC pages for
`UIResponder.keyboard{Will,Did}{Show,Hide,ChangeFrame}Notification`, which give the
names and the `NSNotification.Name` type but not the string values. The values equal
the symbol names, as in Chameleon `UIWindow.m` (BSD notice in `LICENSE.Chameleon`),
a rung 6 choice; whether Apple's strings are identical is unresolved. The userInfo
key constants and the private `UIKeyboardRenderDidFinishNotification` are not
exported.

## UIDevice

`currentDevice`, `name`, `systemVersion`, `model`, `orientation`, `isMultitaskingSupported`,
the device-orientation notification members, `UIDeviceOrientation` and
`UIDeviceOrientationDidChangeNotification`. Specification, rung 3: the DocC pages for
`UIDevice` and those members. Skeleton, orientation enum order and the notification
string come from Chameleon `UIDevice` (BSD, `LICENSE.Chameleon`). Values, all rung 6:

- `name` and `model` are "Mac": the documentation gives callers without the
  user-assigned-name entitlement a generic, model-like name, and the host name would
  leak the host.
- `systemVersion` is the host macOS version (not an iOS or Mac Catalyst version),
  "major.minor" when the patch is 0, otherwise "major.minor.patch".
- `orientation` is Unknown (no sensor; Chameleon's fixed Portrait would assert a fact
  nobody measured), `isGeneratingDeviceOrientationNotifications` stays NO and the
  begin/end calls have no effect.
- `isMultitaskingSupported` is YES (Chameleon; no documented counterexample).
- The `UIDeviceOrientationDidChangeNotification` string equals the symbol name
  (Chameleon); Apple's value is unverified.

Not implemented, so a call fails with an unrecognized selector instead of returning an
invented value: `systemName`, `userInterfaceIdiom` and `UIUserInterfaceIdiom` (the
public pages do not fix the enum values), `localizedModel`, `identifierForVendor`, and
the battery and proximity members.

## NSCollectionLayoutItem

`NSCollectionLayoutItem` implements the documented size-only factory, size getter,
mutable directional content insets, copied edge spacing and independent NSCopying.
Rung 3: Apple [item](https://developer.apple.com/documentation/uikit/nscollectionlayoutitem),
[factory](https://developer.apple.com/documentation/uikit/nscollectionlayoutitem/init(layoutsize:)),
[insets](https://developer.apple.com/documentation/uikit/nscollectionlayoutitem/contentinsets),
and [spacing](https://developer.apple.com/documentation/uikit/nscollectionlayoutitem/edgespacing)
documentation, including published Objective-C declaration variants. Rung 2: the
existing AppKit NSLayoutConstraint.h directional inset type is reused. Zero initial
insets, nil initial spacing and finite/type rejection are conservative local rung 6
policies; no macOS observation exists. The supplementary-item constructor, groups,
layout calculation and rendering remain unavailable. `tests/src/uikit_layout_item.m`
covers retained size/spacing, directional values, mutation-independent copies, and that
a raising initializer releases the allocated object exactly once.
