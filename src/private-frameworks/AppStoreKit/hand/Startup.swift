// Clean-room hand-written bodies for AppStoreKit startup, restrictions, preferences,
// networking, navigation tabs, locale helpers, and unavailable content presentation.

// body: _$s11AppStoreKit18ManagedRestrictionO9isEnabledSbvg
// Darling has no device management that could set a restriction, so none is reported.
return false
// end

// body: _$s11AppStoreKit10MainScreenO5scale12CoreGraphics7CGFloatVvgZ
return NSScreen.main?.backingScaleFactor ?? 1.0
// end

// body: _$s11AppStoreKit7FeatureO5macOSO9isEnabledSbvg
return false
// end

// body: _$s11AppStoreKit12AppleSiliconC16isSupportEnabledSbvg
return false
// end

// body: _$s11AppStoreKit12AppleSiliconC27makeEnableAlmondFeatureFlagSo010AMSFeatureJ0CSgyFZ
return nil
// end

// body: _$s11AppStoreKit12RestrictionsC011isRunningInB8DemoModeSbvgTj
// Darling has no shop demonstration mode.
return false
// end

// body: _$s11AppStoreKit12RestrictionsC31isAccountModificationRestrictedSbvgTj
// Darling has no account to change, so the answer that claims least is "restricted".
logStub("Restrictions.isAccountModificationRestricted")
return true
// end

// body: _$s11AppStoreKit18makeNetworkInquiryAA0eF0_pyF
final class OfflineNetworkObservation: AppStoreKit.NetworkObservation {}
final class OfflineNetworkInquiry: AppStoreKit.NetworkInquiry {
    var isLikelyReachable: Swift.Bool {
        logStub("NetworkInquiry.isLikelyReachable")
        return false
    }
    func observe(on scheduler: any JetEngine.TaskScheduler, _ handler: @escaping (any AppStoreKit.NetworkInquiry) -> ()) -> any AppStoreKit.NetworkObservation {
        logStub("NetworkInquiry.observe")
        return OfflineNetworkObservation()
    }
}
return OfflineNetworkInquiry()
// end

// body: _$s11AppStoreKit28trackArcadeLaunchAttributionyyAA0efG6ActionCF
// No-op: launch attribution is not reported in Darling.
// end

// body: _$s9JetEngine16LocalPreferencesC11AppStoreKitEAdCvgZ
return JetEngine.LocalPreferences.currentApplication
// end

// body: _$s9JetEngine16LocalPreferencesC11AppStoreKitE42bagOverrideDownloadProgressDisplayWaitTimeAA13PreferenceKeyVySiGvgZ
return JetEngine.PreferenceKey<Swift.Int>("bagOverrideDownloadProgressDisplayWaitTime")
// end

// body: _$s9JetEngine16LocalPreferencesC11AppStoreKitE47bagOverrideDownloadProgressDisplayRemainingTimeAA13PreferenceKeyVySiGvgZ
return JetEngine.PreferenceKey<Swift.Int>("bagOverrideDownloadProgressDisplayRemainingTime")
// end

// body: _$s9JetEngine8OSLoggerV11AppStoreKitE7bannersACvgZ
return JetEngine.OSLogger(subsystem: .init(rawValue: "AppStoreKit"), category: "banners")
// end

// body: _$s9JetEngine20MetricsFieldsContextV11AppStoreKitE05emptyE0ACvgZ
return JetEngine.MetricsFieldsContext()
// end

// body: _$s9JetEngine20MetricsFieldsContextV11AppStoreKitE15adamIdStringKeyAC8PropertyVy_SSGvgZ
return JetEngine.MetricsFieldsContext.Property<Swift.String>(name: "adamIdString")
// end

// body: _$s9JetEngine20MetricsFieldsContextV11AppStoreKitE06createdE018impressionsTracker12adamIdString04pageE8Override8referrer32participatingInCrossfireReferral0oD09preloaded18advertRotationData015searchGhostHintY016contextualAction012deviceWindowY00j8AppendixY0AcA011ImpressionsK0_pSg_SSSgA2TSbSgSDySSypGSgAuD08SearchAdxY8Provider_pSgAD015SearchGhostHintY8Provider_pSgAD6ActionCSgAD012DeviceWindowY8Provider_pSgAD019ImpressionsAppendixY8Provider_pSgtFZ
var ctx = JetEngine.MetricsFieldsContext()
if let adamId = p1 {
    ctx.addValue(adamId, forProperty: Self.adamIdStringKey)
}
return ctx
// end

// body: _$s5JetUI34JUContentUnavailableViewControllerC11AppStoreKitE5error4from14includeMetrics5retryACs5Error_p_AD0M13PagePresenter_pSbyycSgtcfC
self.init(error: p0, presentationContext: .placeholder, retry: p3)
// end

// body: _$s10Foundation4DateV11AppStoreKitE9hasPassed9hourOfDay5sinceSbSi_ACtF
guard self > p1 else { return false }
if self.timeIntervalSince(p1) >= 86400 { return true }
let cal = Calendar.current
if let boundary = cal.nextDate(after: p1, matching: DateComponents(hour: p0, minute: 0, second: 0), matchingPolicy: .nextTime) {
    return boundary <= self
}
return false
// end

// body: _$s10Foundation6LocaleV11AppStoreKitE10isJapaneseSbvg
return languageCode == "ja"
// end

// body: _$s10Foundation6LocaleV11AppStoreKitE15digitsAreArabicSbvgZ
return false
// end

// body: _$s10Foundation6LocaleV11AppStoreKitE20baseWritingDirectionSo09NSWritingH0Vvg
return Locale.characterDirection(forLanguage: languageCode ?? "en") == .rightToLeft ? .rightToLeft : .leftToRight
// end

// body: _$s10Foundation6LocaleV11AppStoreKitE27paragraphLineHeightMultiple12CoreGraphics7CGFloatVvg
return 1.0
// end

// body: _$s10Foundation6LocaleV11AppStoreKitE8isKoreanSbvg
return languageCode == "ko"
// end

// body: _$s10Foundation6LocaleV11AppStoreKitE9isChineseSbvg
return languageCode == "zh"
// end

// body: _$s11AppStoreKit13NavigationTabO8rawValueSSvg
switch self {
case .categories: return "categories"
case .play: return "play"
case .work: return "work"
case .first: return "first"
case .infer: return "infer"
case .arcade: return "arcade"
case .create: return "create"
case .search: return "search"
case .account: return "account"
case .develop: return "develop"
case .loading: return "loading"
case .updates: return "updates"
case .discover: return "discover"
case .previous: return "previous"
case .selected: return "selected"
}
// end

// body: _$s11AppStoreKit13NavigationTabO11pageContextSSvg
return self.rawValue
// end

// body: _$s11AppStoreKit13NavigationTabO2eeoiySbAC_ACtFZ
return p0.rawValue == p1.rawValue
// end

// body: _$s11AppStoreKit0B3TabV10IdentifierO8rawValueSSvg
switch self {
case .categories: return "categories"
case .play: return "play"
case .work: return "work"
case .arcade: return "arcade"
case .create: return "create"
case .search: return "search"
case .account: return "account"
case .develop: return "develop"
case .updates: return "updates"
case .discover: return "discover"
}
// end

// body: _$s11AppStoreKit0B3TabV10IdentifierO8rawValueAESgSS_tcfC
switch p0 {
case "categories": self = .categories
case "play": self = .play
case "work": self = .work
case "arcade": self = .arcade
case "create": self = .create
case "search": self = .search
case "account": self = .account
case "develop": self = .develop
case "updates": self = .updates
case "discover": self = .discover
default: return nil
}
// end

// body: _$s11AppStoreKit0B3TabV10IdentifierO010navigationD0AESgAA010NavigationD0O_tcfC
self.init(rawValue: p0.rawValue)
// end

// body: _$s11AppStoreKit19DiagnosticsReporterC_13onReportError0fG8IncidentAC9JetEngine13MetricsLoggerC13ConfigurationV_ys0H0_pcSgyAF10JSIncidentVcSgtcfc
// Diagnostics reporter keeps no remote telemetry pipeline.
// end

// body: _$s11AppStoreKit19DiagnosticsReporterC13flushRecorderyyAA014RenderPipelineD0V0G0CF
// No-op.
// end

// body: _$s11AppStoreKit19DiagnosticsReporterC20flushBootstrapLoggeryy9JetEngine06ReplayH0CF
// No-op.
// end

// body: _$s11AppStoreKit19JSFreshnessWatchdogC3bag12isOfflineBag0fH6Policy14networkInquiry7processAC9JetEngine0I0V_SbAA0ihJ0VSgAA07NetworkL0_pSo14AMSProcessInfoCSgtcfC
// Watchdog initialized without background refresh timers.
// end

// body: _$s11AppStoreKit19JSFreshnessWatchdogC18didFinishBootstrapyyF
// No-op.
// end

// body: _$s11AppStoreKit19JSFreshnessWatchdogC19willEnterForegroundyyF
// No-op.
// end

// body: _$s11AppStoreKit19JSFreshnessWatchdogC43debugAlwaysTreatResidentSessionAsInvalidKey9JetEngine010PreferenceM0VySbGvgZ
return JetEngine.PreferenceKey<Swift.Bool>("debugAlwaysTreatResidentSessionAsInvalidKey")
// end

// body: _$s11AppStoreKit19JSFreshnessWatchdogC15BootstrapReasonO2eeoiySbAE_AEtFZ
switch (p0, p1) {
case (.bagExpired, .bagExpired), (.debugging, .debugging): return true
default: return false
}
// end

// body: _$s11AppStoreKit0A17EnterMetricsEventO8makeData9enterKind9JetEngine0eH0VAC0dJ0O_tFZ
// No field name is known and nothing reports the event, so it has no fields.
logStub("EnterMetricsEvent.makeData")
return JetEngine.MetricsData(fields: [:])
// end

// body: _$s11AppStoreKit0A16ExitMetricsEventO8makeData9JetEngine0eH0VyFZ
// No field name is known and nothing reports the event, so it has no fields.
logStub("ExitMetricsEvent.makeData")
return JetEngine.MetricsData(fields: [:])
// end

// body: _$s11AppStoreKit27ResilientDeepLinkControllerO09removeNondE5Links3bagyAA14ASKBagContractC_tFZ
// No-op.
// end

// body: _$s11AppStoreKit27ResilientDeepLinkControllerO35preventDismissingArticlesForFlowUrl_3bagSb10Foundation3URLVSg_AA14ASKBagContractCtFZ
return false
// end
