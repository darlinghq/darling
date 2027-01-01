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
// Darling has no system symbols to load.
return nil
// end

// body: _$s11AppStoreKit11SystemImageO4load_4with20includePrivateImagesSo7NSImageCSS_So0K19SymbolConfigurationCSgSbtFZ
// Darling has no system symbols, and the result is not optional: a blank image.
logStub("SystemImage.load")
return NSImage(size: NSSize(width: 16, height: 16))
// end

// body: _$s11AppStoreKit11SystemImageO4load_4withSo7NSImageCAC_So0H19SymbolConfigurationCSgtFZ
// Darling has no system symbols, and the result is not optional: a blank image.
logStub("SystemImage.load")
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
self.init(name: nil, dynamicProvider: { appearance in
    appearance.name.rawValue.contains("Dark") ? p1 : p0
})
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

// body: _$sSo6CGRectV11AppStoreKitE5frame20pinnedAtBottomLeftOf2ofA2B_So6CGSizeVtFZ
return CGRect(
    x: p0.minX,
    y: p0.maxY - p1.height,
    width: p1.width,
    height: p1.height
)
// end

// body: _$sSo6CGRectV11AppStoreKitE5frame22pinnedAtBottomCenterOf2ofA2B_So6CGSizeVtFZ
return CGRect(
    x: p0.minX + (p0.width - p1.width) / 2,
    y: p0.maxY - p1.height,
    width: p1.width,
    height: p1.height
)
// end

// body: _$sSo6CGSizeV11AppStoreKitE12minDimension12CoreGraphics7CGFloatVvg
return min(width, height)
// end

// body: _$sSo6CGSizeV11AppStoreKitE15sizeByModifying5width6heightAB12CoreGraphics7CGFloatV_AItF
return CGSize(width: width + p0, height: height + p1)
// end

// body: _$sSo6CGSizeV11AppStoreKitE6scaledyAB12CoreGraphics7CGFloatVF
return CGSize(width: width * p0, height: height * p0)
// end

// body: _$sSo33JUTraitEnvironmentLayoutDirectionV11AppStoreKitEyABSo015NSUserInterfacecD0VcfC
self = (p0 == .rightToLeft) ? .rightToLeft : .leftToRight
// end

// body: _$sSo18NSAttributedStringC11AppStoreKitE5emptyABvgZ
return NSAttributedString(string: "")
// end

// body: _$sSo18NSAttributedStringC11AppStoreKitE4text17hyphenationFactorABSS_SftcfC
let style = NSMutableParagraphStyle()
style.hyphenationFactor = p1
self.init(string: p0, attributes: [.paragraphStyle: style])
// end

// body: _$sSo23NSDirectionalEdgeInsetsV11AppStoreKitE04edgeC0So06NSEdgeC0Vvg
return NSEdgeInsets(top: top, left: leading, bottom: bottom, right: trailing)
// end

// body: _$sSo23NSDirectionalEdgeInsetsV11AppStoreKitE25insetsWithLayoutDirection2inSo06NSEdgeC0V5JetUI0M16TraitEnvironment_p_tF
return NSEdgeInsets(top: top, left: leading, bottom: bottom, right: trailing)
// end

// body: _$sSo12NSEdgeInsetsV11AppStoreKitE10horizontal4left5rightAB12CoreGraphics7CGFloatV_AItFZ
return NSEdgeInsets(top: 0, left: p0, bottom: 0, right: p1)
// end

// body: _$sSo12NSEdgeInsetsV11AppStoreKitE19withLayoutDirection2inAB5JetUI0J16TraitEnvironment_p_tF
return self
// end

// body: _$sSo12NSEdgeInsetsV11AppStoreKitE19withLayoutDirectionyABSo018JUTraitEnvironmentgH0VF
return self
// end

// body: _$sSo18NSNotificationNamea11AppStoreKitE23VideoDecoderUnavailableABvgZ
return NSNotification.Name("ASKVideoDecoderUnavailableNotification")
// end

// body: _$sSo18NSNotificationNamea11AppStoreKitE30AutoPlayVideoSettingsDidChangeABvgZ
return NSNotification.Name("ASKAutoPlayVideoSettingsDidChangeNotification")
// end

// body: _$sSo6NSViewC11AppStoreKitE11elementKindSSvgZ
return String(describing: self)
// end

// body: _$sSo6NSViewC11AppStoreKitE18matchesElementKindySbSSFZ
return p0 == String(describing: self)
// end

// body: _$sSo6NSViewC11AppStoreKitE22defaultReuseIdentifierSSvgZ
return String(describing: self)
// end

// body: _$s12CoreGraphics7CGFloatV11AppStoreKitE10allColumnsACvgZ
return CGFloat.greatestFiniteMagnitude
// end

// body: _$s12CoreGraphics7CGFloatV11AppStoreKitE11solvedValue7between3and8forInputA2C_A2CtFZ
return p0 + (p1 - p0) * p2
// end

// --- Swift stdlib extensions ---

// body: _$sSa11AppStoreKitE10isNotEmptySbvg
return !isEmpty
// end

// body: _$sSl11AppStoreKitE4safe7ElementQzSg5IndexQz_tcig
return indices.contains(p0) ? self[p0] : nil
// end

// body: _$sSS11AppStoreKitE25withAXAutoFocusIdentifierSSyF
return self
// end

// --- Trackers, observers, and video/network delegates ---

// members: InitialViewportDisplayTracker
private let _isEnabled: Swift.Bool
private var _isTracking: Swift.Bool
private var _onInitialViewportDisplayed: (() -> ())? = nil
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC9isEnabledACSb_tcfc
self._isEnabled = p0
self._isTracking = p0
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC9isEnabledSbvg
return _isEnabled
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC10isTrackingSbvg
return _isTracking
// end

// get: _$s11AppStoreKit29InitialViewportDisplayTrackerC02ondE9DisplayedyycSgvs
return _onInitialViewportDisplayed
// end

// set: _$s11AppStoreKit29InitialViewportDisplayTrackerC02ondE9DisplayedyycSgvs
_onInitialViewportDisplayed = newValue
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC012pageDidApplyD8SnapshotyyF
if _isTracking {
    _isTracking = false
    _onInitialViewportDisplayed?()
}
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC07cellDidF02aty10Foundation9IndexPathV_tF
// No-op.
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC13pageDidScrollyyF
// No-op.
// end

// body: _$s11AppStoreKit29InitialViewportDisplayTrackerC19updateOnScreenCellsyyShy10Foundation9IndexPathVGF
// No-op.
// end

// members: ImpressionsCalculator
private var _viewBounds: CGRect = .zero
private var _isVisible: Swift.Bool = false
// end

// body: _$s11AppStoreKit21ImpressionsCalculatorC23impressionableThreshold7trackerAC12CoreGraphics7CGFloatV_9JetEngine0D7Tracker_ptcfc
// No-op offline impressions calculator.
// end

// get: _$s11AppStoreKit21ImpressionsCalculatorC10viewBoundsSo6CGRectVvs
return _viewBounds
// end

// set: _$s11AppStoreKit21ImpressionsCalculatorC10viewBoundsSo6CGRectVvs
_viewBounds = newValue
// end

// get: _$s11AppStoreKit21ImpressionsCalculatorC9isVisibleSbvs
return _isVisible
// end

// set: _$s11AppStoreKit21ImpressionsCalculatorC9isVisibleSbvs
_isVisible = newValue
// end

// body: _$s11AppStoreKit21ImpressionsCalculatorC05childE03for10viewBoundsACSg9JetEngine17ImpressionMetricsV2IDV_So6CGRectVSgtF
return nil
// end

// body: _$s11AppStoreKit21ImpressionsCalculatorC10addElement_2aty9JetEngine17ImpressionMetricsV_So6CGRectVtF
// No-op.
// end

// body: _$s11AppStoreKit21ImpressionsCalculatorC13removeElementyy9JetEngine17ImpressionMetricsVF
// No-op.
// end

// body: _$s11AppStoreKit21ImpressionsCalculatorC17removeAllElementsyyF
// No-op.
// end

// body: _$s11AppStoreKit21ImpressionsCalculatorC27increaseImpressionableFrame10forElement2by11isContainery9JetEngine17ImpressionMetricsV_So6CGRectVSbtF
// No-op.
// end

// body: _$s11AppStoreKit37ImpressionsCollectionElementsObserverC28componentTypeMappingProvider21impressionsCalculatorAcA014ShelfComponentijK0_p_AA0dM0CSgtcfc
// No-op.
// end

// body: _$s11AppStoreKit25ImpressionsScrollObserverCyAcA0D10CalculatorCSgcfc
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC23isGlobalAutoPlayEnabled15metricsPipelineACSb_9JetEngine07MetricsM0Vtcfc
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC013pauseAutoPlayD0yyFTj
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC014resumeAutoPlayD0yyFTj
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC05resete22OrderAndResumeAutoPlayD0yyFTj
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC23setParentViewControlleryySo06NSViewJ0CFTj
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC8register9videoView0H9ContaineryAA0dI8Protocol_pSg_AA0diJ0_pSgtFTj
// No-op.
// end

// body: _$s11AppStoreKit24VideoPlaybackCoordinatorC10unregister9videoView0H9Container07pausingE0yAA0dI8Protocol_pSg_AA0diJ0_pSgSbtFTj
// No-op.
// end

// body: _$s11AppStoreKit27VideoPlaybackScrollObserverCyAcA0dE11CoordinatorCSgcfc
// No-op.
// end

// body: _$s11AppStoreKit43VideoRegistrationCollectionElementsObserverCACycfc
// No-op.
// end

// body: _$s11AppStoreKit16VideoViewManagerC14networkInquiry15metricsPipelineAcA07NetworkH0_pSg_9JetEngine07MetricsJ0VSgtcfc
// No-op.
// end

// body: _$s11AppStoreKit19URLProtocolDelegateC11dialogStyleA2C06DialogG0OSg_tcfc
// No-op.
// end

// --- ASKBagContract offline defaults ---

// body: _$s11AppStoreKit14ASKBagContractC034refreshArcadeEntitlementsOnLoadingG4ViewSbvg
return false
// end

// body: _$s11AppStoreKit14ASKBagContractC10accountURL10Foundation0G0VSgvg
return nil
// end

// body: _$s11AppStoreKit14ASKBagContractC10charityURL10Foundation0G0VSgvg
return nil
// end

// body: _$s11AppStoreKit14ASKBagContractC12fetchTimeoutSdvg
return 30.0
// end

// body: _$s11AppStoreKit14ASKBagContractC17isArcadeSupportedSbvg
return false
// end

// body: _$s11AppStoreKit14ASKBagContractC19enabledAdPlacementsSayAC0G17PlacementBagValueOGvg
return []
// end

// body: _$s11AppStoreKit14ASKBagContractC21arcadeProductFamilyIdSSSgvg
return nil
// end

// body: _$s11AppStoreKit14ASKBagContractC22metricsPageRenderTopicSSvg
// No topic: nothing is reported.
return ""
// end

// body: _$s11AppStoreKit14ASKBagContractC23arePreordersCancellableSbvg
return false
// end

// body: _$s11AppStoreKit14ASKBagContractC23impressionableThresholdSdvg
return 1.0
// end

// body: _$s11AppStoreKit14ASKBagContractC27defaultAutoPlayVideoSettingSSSgvg
return "off"
// end

// body: _$s11AppStoreKit14ASKBagContractC28allowArcadeLaunchAttributionSbvg
return false
// end

// body: _$s11AppStoreKit14ASKBagContractC29resetableIdentifierNamespacesSaySSGvg
return []
// end

// body: _$s11AppStoreKit14ASKBagContractC31arcadeSubscribePageDismissDelaySdvg
return 0.0
// end

// body: _$s11AppStoreKit14ASKBagContractC31downloadProgressDisplayWaitTimeSivg
return 0
// end

// body: _$s11AppStoreKit14ASKBagContractC31enableInitialViewportArtworkFixSbvg
return false
// end

// body: _$s11AppStoreKit14ASKBagContractC32impressionableViewablePercentageSdvg
return 0.5
// end

// body: _$s11AppStoreKit14ASKBagContractC36downloadProgressDisplayRemainingTimeSivg
return 0
// end

// body: _$s11AppStoreKit14ASKBagContractC37productPageDownloadingOrderingTimeoutSdvg
return 0.0
// end

// body: _$s11AppStoreKit14ASKBagContractC39isProductPageDownloadingOrderingEnabledSbvg
return false
// end

// body: _$s11AppStoreKit14ASKBagContractC4tabsSayAA0B3TabVGvg
return []
// end

// body: _$s11AppStoreKit14ASKBagContractC9redeemURL10Foundation0G0VSgvg
return nil
// end
