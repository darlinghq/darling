// Clean-room hand-written bodies for AppStoreKit launch diagnostics, metrics, onboarding,
// colors, geometry, text/view extensions, system images, bag defaults, and observers.

// --- RenderPipelineDiagnostics.Recorder ---

// body: _$s11AppStoreKit25RenderPipelineDiagnosticsV8RecorderCAEycfc
// No-op recorder.
// end

// --- PendingAppLaunch ---

// body: _$s11AppStoreKit07PendingA6LaunchO09didFailToE0yyFZ
// No-op.
// end

// body: _$s11AppStoreKit07PendingA6LaunchO09didFinishE014postEventUsing5topicy9JetEngine15MetricsPipelineV_SStFZ
// No-op.
// end

// --- PageMetricsEvent / PageRenderMetricsEvent / PendingPageRender ---

// body: _$s11AppStoreKit16PageMetricsEventC5error7pageUrlACs5Error_pSg_SSSgtcfc
// Minimal offline event.
// end

// members: PageRenderMetricsEvent
private static var _lastInteractionTime: Swift.Double = 0
// end

// get: _$s11AppStoreKit22PageRenderMetricsEventC19lastInteractionTimeSdvsZ
return _lastInteractionTime
// end

// set: _$s11AppStoreKit22PageRenderMetricsEventC19lastInteractionTimeSdvsZ
_lastInteractionTime = newValue
// end

// members: PendingPageRender
private var _isLayoutPending: Swift.Bool = false
private var _appearTime: Swift.Double? = nil
private var _disappearTime: AppStoreKit.PendingPageRender.DisappearTimeAndReason? = nil
// end

// get: _$s11AppStoreKit17PendingPageRenderC08isLayoutD0Sbvs
return _isLayoutPending
// end

// set: _$s11AppStoreKit17PendingPageRenderC08isLayoutD0Sbvs
_isLayoutPending = newValue
// end

// get: _$s11AppStoreKit17PendingPageRenderC10appearTimeSdSgvs
return _appearTime
// end

// set: _$s11AppStoreKit17PendingPageRenderC10appearTimeSdSgvs
_appearTime = newValue
// end

// get: _$s11AppStoreKit17PendingPageRenderC13disappearTimeAC09DisappearH9AndReasonVSgvs
return _disappearTime
// end

// set: _$s11AppStoreKit17PendingPageRenderC13disappearTimeAC09DisappearH9AndReasonVSgvs
_disappearTime = newValue
// end

// body: _$s11AppStoreKit17PendingPageRenderC27tryToEstablishUserReadyTimeyyF
// No-op.
// end

// body: _$s11AppStoreKit17PendingPageRenderC22DisappearTimeAndReasonV6reason12timeIntervalAE9JetEngine08ViewWillgJ0V_SdtcfC
// Stored values not needed offline.
// end

// --- MetricsActivity ---

// members: MetricsActivity
private static let _current = AppStoreKit.MetricsActivity()
private var _arcadeSubscriptionManager: AppStoreKit.ArcadeSubscriptionManager? = nil
private init() {}
// end

// body: _$s11AppStoreKit15MetricsActivityC7currentACvgZ
return _current
// end

// body: _$s11AppStoreKit15MetricsActivityC13changeContextyySSFTj
// No-op.
// end

// body: _$s11AppStoreKit15MetricsActivityC15setReferrerDatayyAA0gH0VFTj
// No-op.
// end

// body: _$s11AppStoreKit15MetricsActivityC16contextualActionAA0G0CSgvgTj
return nil
// end

// body: _$s11AppStoreKit15MetricsActivityC17currentPageFieldsSDySSypGSgvgTj
return nil
// end

// body: _$s11AppStoreKit15MetricsActivityC21changePageReferrerUrlyySSSgFTj
// No-op.
// end

// get: _$s11AppStoreKit15MetricsActivityC25arcadeSubscriptionManagerAA06ArcadegH0CSgvsTj
return _arcadeSubscriptionManager
// end

// set: _$s11AppStoreKit15MetricsActivityC25arcadeSubscriptionManagerAA06ArcadegH0CSgvsTj
_arcadeSubscriptionManager = newValue
// end

// body: _$s11AppStoreKit15MetricsActivityC35currentSearchAdRotationDataProviderAA0ghijK0_pSgvgTj
return nil
// end

// body: _$s11AppStoreKit15MetricsActivityC9preloadedSbSgvgTj
return false
// end

// --- PersonalizedMediaTokenService / ResilientDeepLinkController / UpdateStore / UserEngagementManager ---

// body: _$s11AppStoreKit29PersonalizedMediaTokenServiceC05mediaF28AccountDidChangeNotificationSo18NSNotificationNameavgZ
return NSNotification.Name("ASKPersonalizedMediaTokenAccountDidChangeNotification")
// end

// body: _$s11AppStoreKit27ResilientDeepLinkControllerO011fetchLatestdeF03bagAA0abeF0VSgAA14ASKBagContractC_tFZ
return nil
// end

// body: _$s11AppStoreKit27ResilientDeepLinkControllerO05storeeF0_3bagyAA0abeF0V_AA14ASKBagContractCSgtFZ
// No-op.
// end

// body: _$s11AppStoreKit27ResilientDeepLinkControllerO09removeAllE5LinksyyFZ
// No-op.
// end

// members: UpdateStore
private static let _shared = AppStoreKit.UpdateStore()
private init() {}
// end

// body: _$s11AppStoreKit06UpdateB0C6sharedACvgZ
return _shared
// end

// body: _$s11AppStoreKit21UserEngagementManagerC20defaultTabIdentifierAA0bH0V0I0OSgvg
return .discover
// end

// --- WelcomeOnboardingStep ---

// members: WelcomeOnboardingStep
private let _privacyIdentifiers: [Swift.String]
private let _whatsNewItems: [AppStoreKit.WhatsNewItem]
// end

// body: _$s11AppStoreKit21WelcomeOnboardingStepV3bag13whatsNewItems12userDefaults18privacyIdentifiersAcA14ASKBagContractC_SayAA05WhatsI4ItemVGSgSo06NSUserL0CSgSaySSGSgtcfC
self._privacyIdentifiers = p3 ?? []
self._whatsNewItems = p1 ?? []
// end

// body: _$s11AppStoreKit21WelcomeOnboardingStepV10shouldShowSbvg
// No welcome or privacy step is shown, so none is recorded as seen.
return false
// end

// body: _$s11AppStoreKit21WelcomeOnboardingStepV11markAsShownyyF
// No-op.
// end

// body: _$s11AppStoreKit21WelcomeOnboardingStepV18privacyIdentifiersSaySSGvg
return _privacyIdentifiers
// end

// body: _$s11AppStoreKit21WelcomeOnboardingStepV20enabledWhatsNewItemsSayAA0hI4ItemVGvg
return _whatsNewItems
// end

// body: _$s11AppStoreKit21WelcomeOnboardingStepV30hasUnacknowledgedWhatsNewItemsSbvg
// No welcome or privacy step is shown, so none is recorded as seen.
return false
// end

// --- SystemImage ---

// body: _$s11AppStoreKit11SystemImageO4load7artwork4with20includePrivateImagesSo7NSImageCSgAA7ArtworkC_So0L19SymbolConfigurationCSgSbtFZ
return NSImage(size: NSSize(width: 16, height: 16))
// end

// body: _$s11AppStoreKit11SystemImageO4load_4with20includePrivateImagesSo7NSImageCSS_So0K19SymbolConfigurationCSgSbtFZ
return NSImage(size: NSSize(width: 16, height: 16))
// end

// body: _$s11AppStoreKit11SystemImageO4load_4withSo7NSImageCAC_So0H19SymbolConfigurationCSgtFZ
return NSImage(size: NSSize(width: 16, height: 16))
// end

// --- NSColor extensions ---

// body: _$sSo7NSColorC11AppStoreKitE11defaultLineABvgZ
return NSColor.separatorColor
// end

// body: _$sSo7NSColorC11AppStoreKitE11primaryTextABvgZ
return NSColor.labelColor
// end

// body: _$sSo7NSColorC11AppStoreKitE12tertiaryTextABvgZ
return NSColor.labelColor.withAlphaComponent(0.35)
// end

// body: _$sSo7NSColorC11AppStoreKitE13secondaryTextABvgZ
return NSColor.labelColor.withAlphaComponent(0.6)
// end

// body: _$sSo7NSColorC11AppStoreKitE17defaultBackgroundABvgZ
return NSColor.windowBackgroundColor
// end

// body: _$sSo7NSColorC11AppStoreKitE21placeholderBackgroundABvgZ
return NSColor.controlBackgroundColor
// end

// body: _$sSo7NSColorC11AppStoreKitE23defaultButtonTitleColorABvgZ
return NSColor.white
// end

// body: _$sSo7NSColorC11AppStoreKitE27componentBackgroundStandoutABvgZ
return NSColor.controlBackgroundColor
// end

// body: _$sSo7NSColorC11AppStoreKitE28defaultButtonBackgroundColorABvgZ
return NSColor.controlAccentColor
// end

// body: _$sSo7NSColorC11AppStoreKitE5light4darkA2B_ABtcfC
if let c = p0.usingColorSpace(.sRGB) {
    self.init(srgbRed: c.redComponent, green: c.greenComponent, blue: c.blueComponent, alpha: c.alphaComponent)
} else {
    self.init(srgbRed: 0, green: 0, blue: 0, alpha: 1)
}
// end

// body: _$sSo7NSColorC11AppStoreKitE7appTintABvgZ
return NSColor.systemBlue
// end

// --- Geometry and AppKit extensions ---

// body: _$sSo7CGPointV11AppStoreKitE13pointByMoving1x1yAB12CoreGraphics7CGFloatV_AItF
return CGPoint(x: self.x + p0, y: self.y + p1)
// end

// body: _$sSo7CGPointV11AppStoreKitE7roundedyABs25FloatingPointRoundingRuleOF
return CGPoint(x: self.x.rounded(p0), y: self.y.rounded(p0))
// end

// body: _$sSo6CGRectV11AppStoreKitE19withLayoutDirection5using10relativeToABSo17JUTraitCollectionC_ABtF
return self
// end

// body: _$sSo6CGRectV11AppStoreKitE5frame14centeredWithin2ofA2B_So6CGSizeVtFZ
return CGRect(
    x: p0.minX + (p0.width - p1.width) / 2,
    y: p0.minY + (p0.height - p1.height) / 2,
    width: p1.width,
    height: p1.height
)
// end

// body: _$sSo6CGRectV11AppStoreKitE5frame19pinnedAtTopCenterOf2ofA2B_So6CGSizeVtFZ
return CGRect(
    x: p0.minX + (p0.width - p1.width) / 2,
    y: p0.minY,
    width: p1.width,
    height: p1.height
)
// end
