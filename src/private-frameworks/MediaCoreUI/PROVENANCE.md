# MediaCoreUI.framework provenance

There is no public documentation. The install path and Swift type, protocol, property, method, enum case, view modifier, and conformance signatures come from the load commands and import records of Mac Catalyst applications that link `/System/iOSSupport/System/Library/PrivateFrameworks/MediaCoreUI.framework`. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Mac Catalyst install path (`/System/iOSSupport/System/Library/PrivateFrameworks/MediaCoreUI.framework`) | observed from application load commands |
| Swift type, protocol, property, method, enum case, view modifier, and conformance signatures (`DeviceMetrics`, `MCUINamespace`, `TrailingBadge`, `WaveformState`/`WaveformView`/`WaveformColorPalette`, `FittedText`/`FittedTextStack`/`FittedTextContentBuilder`, `BubbleImage`/`BubbleTip`, `Backdrop`/`BackdropView`/`BackdropLayerView`/`BackdropLayerHostView`, `ScopeBar`/`ScopeBarItemRepresentable`, `ViewLookup`/`ViewProvider`/`NowPlayingViewProviderProxy`/`ContentLookup`/`ContentLookup2`/`ContentLookupItem`, `NowPlayingLayoutBuilder`, `NowPlayingLookupID`/`NowPlayingButtonID`/`NowPlayingGeometryIdentifier`/`NowPlayingHostedContentID`/`NowPlayingMiniPlayerAccessoryID`, `NowPlayingMiniPlayerAccessoryLayout`/`HeaderLayout`/`FooterLayout`/`MetadataAccessoryLayout`, `NowPlayingArtworkTreatment` treatments, `NowPlayingCurrentItem`, `NowPlayingQueue`/`Row`/`Section`, `NowPlayingViewModel`, `NowPlayingController`, `NowPlayingHostedContentSession`/`NowPlayingHostedViewController`/`Container`/`ToggleButton`, `NowPlayingViewController`/`Delegate`, `CGFloat`/`CGSize`/`UIEdgeInsets`/`UIFont`/`SwiftUI.View`/`SwiftUI.EnvironmentValues`/`UITabBarController` extensions) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from dispatch thunk (`Tj`), property descriptor (`vpMV`), opaque return type (`QOMQ`), and resilient enum case constructor (`FWC`) symbols |
| `UIFontWeight` typed extensible enum (`NS_TYPED_EXTENSIBLE_ENUM` in `UIFontDescriptor.h`) | public UIKit documentation |
| `MPCVideoOutput` Objective-C protocol name (`swift/Shims/MediaCoreUIShims.h`) | protocol name demangled from imports; empty protocol declaration is a guess |
| `NowPlayingBackdropGroupName` default string value, local SwiftUI/UIKit view rendering, environment storage, layout builder, playback position elapsed-time calculation, and state management semantics | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
