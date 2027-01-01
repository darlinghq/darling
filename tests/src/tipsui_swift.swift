// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The names of TipsUI that the Tips app imports, and what its models do without content. No window is made.

import AppIntents
import Combine
import Darwin
import Foundation
import PegasusAPI
import SwiftUI
import TipsCore
import TipsUI

nonisolated(unsafe) var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL: \(what)")
		failures += 1
	}
}

let imported = """
$s12CoreGraphics7CGFloatV6TipsUIE23tipsWindowDefaultHeightACvgZ
$s6TipsUI0A11LandingViewV05SwiftB00D0AAMc
$s6TipsUI0A11LandingViewV10currentTip20collectionIdentifier03tipH0AC05SwiftB07BindingVySo6TPSTipCSgG_SSSgANtcfC
$s6TipsUI0A11LandingViewVMa
$s6TipsUI0A11LandingViewVMn
$s6TipsUI0A12ContentModelC04lastC5ErrorSo7NSErrorCSgvgTj
$s6TipsUI0A12ContentModelC06updateC015alwaysShowIntroySb_tFTj
$s6TipsUI0A12ContentModelC10collection16forTipIdentifierSo13TPSCollectionCSgSSSg_tFTj
$s6TipsUI0A12ContentModelC10collection23forCollectionIdentifierSo13TPSCollectionCSgSSSg_tFTj
$s6TipsUI0A12ContentModelC10currentTipSo6TPSTipCSgvgTj
$s6TipsUI0A12ContentModelC10currentTipSo6TPSTipCSgvgTq
$s6TipsUI0A12ContentModelC10currentTipSo6TPSTipCSgvpMV
$s6TipsUI0A12ContentModelC10currentTipSo6TPSTipCSgvsTj
$s6TipsUI0A12ContentModelC11Observation10ObservableAAMc
$s6TipsUI0A12ContentModelC16contentDidUpdate7Combine18PassthroughSubjectCyyts5NeverOGvg
$s6TipsUI0A12ContentModelC16sharedVariantTipSo6TPSTipCSgvgTj
$s6TipsUI0A12ContentModelC16sharedVariantTipSo6TPSTipCSgvsTj
$s6TipsUI0A12ContentModelC17currentCollectionSo13TPSCollectionCSgvgTj
$s6TipsUI0A12ContentModelC17currentCollectionSo13TPSCollectionCSgvsTj
$s6TipsUI0A12ContentModelC22pendingSharedVariantIDSSSgvgTj
$s6TipsUI0A12ContentModelC22pendingSharedVariantIDSSSgvsTj
$s6TipsUI0A12ContentModelC26shouldDisplaySharedVariantSbvgTj
$s6TipsUI0A12ContentModelC26shouldDisplaySharedVariantSbvgTq
$s6TipsUI0A12ContentModelC26shouldDisplaySharedVariantSbvpMV
$s6TipsUI0A12ContentModelC26shouldDisplaySharedVariantSbvsTj
$s6TipsUI0A12ContentModelC3tip13forIdentifierSo6TPSTipCSgSSSg_tFTj
$s6TipsUI0A12ContentModelC4tips23forCollectionIdentifierSaySo6TPSTipCGSgSSSg_tFTj
$s6TipsUI0A12ContentModelC6sharedACXDyFZ
$s6TipsUI0A12ContentModelC7loadingSbvgTj
$s6TipsUI0A12ContentModelC9appActiveyyFZ
$s6TipsUI0A12ContentModelC9hasLoadedSbvgTj
$s6TipsUI0A15AnalyticsHelperC26currentContentViewedMethodSSvsTj
$s6TipsUI0A15AnalyticsHelperC6sharedACvgZ
$s6TipsUI0A15AnalyticsHelperCMa
$s6TipsUI14SearchLocationO11landingPageyA2CmFWC
$s6TipsUI14SearchLocationO17allUserGuidesPageyA2CmFWC
$s6TipsUI14SearchLocationO17searchResultsPageyA2CmFWC
$s6TipsUI14SearchLocationO3tipyA2CmFWC
$s6TipsUI14SearchLocationO7unknownyA2CmFWC
$s6TipsUI14SearchLocationO8rawValueSSvg
$s6TipsUI14SearchLocationO9userGuideyA2CmFWC
$s6TipsUI14SearchLocationOMa
$s6TipsUI14SearchLocationOMn
$s6TipsUI15LandingTileItemC0dE4TypeO13tipCollectionyA2EmFWC
$s6TipsUI15LandingTileItemC0dE4TypeO2eeoiySbAE_AEtFZ
$s6TipsUI15LandingTileItemC0dE4TypeO9userGuideyA2EmFWC
$s6TipsUI15LandingTileItemC0dE4TypeOMa
$s6TipsUI15LandingTileItemC10identifierSSvg
$s6TipsUI15LandingTileItemC10identifierSSvpMV
$s6TipsUI15LandingTileItemC4textSSSgvg
$s6TipsUI15LandingTileItemC4typeAC0dE4TypeOvg
$s6TipsUI15LandingTileItemC5titleSSSgvg
$s6TipsUI15LandingTileItemC7topicIdSSSgvg
$s6TipsUI15LandingTileItemC8bundleIdSSSgvg
$s6TipsUI15LandingTileItemC8documentSo11TPSDocumentCvg
$s6TipsUI15LandingTileItemC8footnoteSSSgvg
$s6TipsUI15LandingTileItemCMa
$s6TipsUI15LandingTileItemCMn
$s6TipsUI15RemoteImageViewV10identifier3url8isLoaded11placeholderACyxGSSSg_10Foundation3URLVSg05SwiftB07BindingVySbGSgxyXEtcfC
$s6TipsUI15RemoteImageViewVAA05SwiftB05ColorVRszrlE10identifier3url8isLoadedACyAFGSSSg_10Foundation3URLVSgAD7BindingVySbGSgtcfC
$s6TipsUI15RemoteImageViewVMn
$s6TipsUI15RemoteImageViewVyxG05SwiftB00E0AAMc
$s6TipsUI15RemoteVideoViewV05SwiftB00E0AAMc
$s6TipsUI15RemoteVideoViewV9viewModel018showReplayButtonAtD3End13isImageLoadedAcA013DocumentAsseteG0C_05SwiftB07BindingVySbGALSgtcfC
$s6TipsUI15RemoteVideoViewVMa
$s6TipsUI15RemoteVideoViewVMn
$s6TipsUI18ContentMessageViewV05SwiftB00E0AAMc
$s6TipsUI18ContentMessageViewV4with8maxWidthAcA0cdE5ModelC_12CoreGraphics7CGFloatVtcfC
$s6TipsUI18ContentMessageViewVMa
$s6TipsUI18ContentMessageViewVMn
$s6TipsUI18SearchResultsModelC013pegasusBackedC0Sbvg
$s6TipsUI18SearchResultsModelC10searchTermSSvgTj
$s6TipsUI18SearchResultsModelC14searchLocationAA0cG0OvsTj
$s6TipsUI18SearchResultsModelC15supportArticlesSay0A4Core14SupportArticleCGvgTj
$s6TipsUI18SearchResultsModelC16tipsLandingItemsSayAA0G8TileItemCGvgTj
$s6TipsUI18SearchResultsModelC18deviceExpertResult10PegasusAPI019Apple_Parsec_Deviceg25_V0alpha_ClientComponent_mgH0VSgvgTj
$s6TipsUI18SearchResultsModelC18deviceExpertResult10PegasusAPI019Apple_Parsec_Deviceg25_V0alpha_ClientComponent_mgH0VSgvgTq
$s6TipsUI18SearchResultsModelC18deviceExpertResult10PegasusAPI019Apple_Parsec_Deviceg25_V0alpha_ClientComponent_mgH0VSgvpMV
$s6TipsUI18SearchResultsModelC18deviceExpertResult10PegasusAPI019Apple_Parsec_Deviceg25_V0alpha_ClientComponent_mgH0VSgvsTj
$s6TipsUI18SearchResultsModelC6topicsSay0A4Core14UserGuideTopicCGvgTj
$s6TipsUI18SearchResultsModelCMn
$s6TipsUI19MacHelpContentModelC013searchResultsF0AA06SearchhF0CvgTj
$s6TipsUI19MacHelpContentModelC013searchResultsF0AA06SearchhF0CvgTq
$s6TipsUI19MacHelpContentModelC013searchResultsF0AA06SearchhF0CvpMV
$s6TipsUI19MacHelpContentModelC013searchResultsF0AA06SearchhF0CvsTj
$s6TipsUI19MacHelpContentModelC017featuredAssetViewF0AA08DocumenthiF0CSgvgTj
$s6TipsUI19MacHelpContentModelC10assetsInfo7forItem11colorScheme0A4Core09TPSAssetsH0CSgAA011LandingTileJ0C_05SwiftB005ColorL0OtF
$s6TipsUI19MacHelpContentModelC10searchTermSSvgTj
$s6TipsUI19MacHelpContentModelC11deviceItemsSayAA15LandingTileItemCGSgvgTj
$s6TipsUI19MacHelpContentModelC13appCategoriesSaySSGSgvgTj
$s6TipsUI19MacHelpContentModelC16mainFeaturedItemAA011LandingTileI0CSgvgTj
$s6TipsUI19MacHelpContentModelC16searchIdentifierSSSgvgTj
$s6TipsUI19MacHelpContentModelC17allUserGuideItemsSayAA15LandingTileItemCGSgvg
$s6TipsUI19MacHelpContentModelC18colorSchemeUpdated_12shouldReloady05SwiftB005ColorH0O_SbtF
$s6TipsUI19MacHelpContentModelC18featuredTopicItemsSayAA15LandingTileItemCGSgvgTj
$s6TipsUI19MacHelpContentModelC18logTipSearchResult3tipySo6TPSTipC_tF
$s6TipsUI19MacHelpContentModelC18tipCollectionItemsSayAA15LandingTileItemCGSgvgTj
$s6TipsUI19MacHelpContentModelC19thumbnailAssetsInfo7forItem11colorScheme0A4Core09TPSAssetsI0CSgAA011LandingTileK0C_05SwiftB005ColorM0OtF
$s6TipsUI19MacHelpContentModelC19updateSearchResults7forText10identifierySS_SSSgtF
$s6TipsUI19MacHelpContentModelC20searchQueryCompletedyycSgvsTj
$s6TipsUI19MacHelpContentModelC23collectionEntityHandler10AppIntents0jH0_pSo13TPSCollectionCcSgvsTj
$s6TipsUI19MacHelpContentModelC3tip24forCorrelationIdentifierSo6TPSTipCSgSSSg_tFTj
$s6TipsUI19MacHelpContentModelC6entity13forIdentifier10AppIntents0J6Entity_pSgSS_tF
$s6TipsUI19MacHelpContentModelC9tileItems11forCategorySayAA15LandingTileItemCGSgSS_tF
$s6TipsUI19MacHelpContentModelCMa
$s6TipsUI19MacHelpContentModelCMn
$s6TipsUI22DeviceExpertClientViewV05SwiftB00F0AAMc
$s6TipsUI22DeviceExpertClientViewV8responseAC05SwiftB07BindingVy10PegasusAPI013Apple_Parsec_cd9_V0alpha_e10Component_cD6ResultVSgG_tcfC
$s6TipsUI22DeviceExpertClientViewVMa
$s6TipsUI22DeviceExpertClientViewVMn
$s6TipsUI22DocumentAssetViewModelC10resetVideoyyFTj
$s6TipsUI22DocumentAssetViewModelC11replayVideoyyFTj
$s6TipsUI22DocumentAssetViewModelC4loadyyFTj
$s6TipsUI22DocumentAssetViewModelC7$player7Combine9PublishedV9PublisherVySo8AVPlayerCSg_GvgTj
$s6TipsUI22DocumentAssetViewModelCMa
$s6TipsUI22DocumentAssetViewModelCMn
$s6TipsUI23ContentMessageViewModelC4type17additionalContext07defaultD0AcA0cD4TypeO_SSSgAItcfc
$s6TipsUI23ContentMessageViewModelC5error07defaultD0ACSo7NSErrorCSg_SSSgtcfC
$s6TipsUI23ContentMessageViewModelCMa
$s6TipsUI7TipViewV05SwiftB00D0AAMc
$s6TipsUI7TipViewV10collection3tip12contentModelACSo13TPSCollectionC_So6TPSTipCAA0a7ContentH0CtcfC
$s6TipsUI7TipViewVMa
$s6TipsUI7TipViewVMn
$s7SwiftUI4ViewP04TipsB0E14onTipActionURL7performQry10Foundation0H0Vc_tF
$s7SwiftUI4ViewP04TipsB0E14onTipActionURL7performQry10Foundation0H0Vc_tFQOMQ
$s7SwiftUI4ViewP04TipsB0E16assetContentModeyQrAA0fG0OF
$s7SwiftUI4ViewP04TipsB0E16assetContentModeyQrAA0fG0OFQOMQ
$s7SwiftUI4ViewP04TipsB0E19onAttributionActionyQry10Foundation3URLVSgcF
$s7SwiftUI4ViewP04TipsB0E19onAttributionActionyQry10Foundation3URLVSgcFQOMQ
OBJC_CLASS_$_TPSImageAssetController
"""

@MainActor
func run() {
	let handle = dlopen(nil, RTLD_NOW)
	var count = 0
	for name in imported.split(separator: "\n") {
		expect(dlsym(handle, String(name)) != nil, "\(name) is not exported")
		count += 1
	}
	expect(count == 130, "\(count) names")

	let model = TipsContentModel.shared()
	expect(model === TipsContentModel.shared(), "one shared model")
	expect(model.hasLoaded && !model.loading && model.lastContentError == nil, "loaded at once")
	var updates = 0
	let subscription = model.contentDidUpdate.sink { updates += 1 }
	model.updateContent(alwaysShowIntro: true)
	TipsContentModel.appActive()
	RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.2))
	expect(updates == 2, "\(updates) updates")
	expect(model.hasLoaded && !model.loading, "still loaded")
	expect(model.collection(forTipIdentifier: "a") == nil && model.collection(forCollectionIdentifier: "a") == nil, "no collection")
	expect(model.tip(forIdentifier: "a") == nil && model.tips(forCollectionIdentifier: "a") == nil, "no tip")
	expect(model.currentTip == nil && !model.shouldDisplaySharedVariant, "nothing current")
	let tip = TPSTip()
	model.currentTip = tip
	expect(model.currentTip === tip, "the tip that was set")
	model.currentTip = nil

	let mac = MacHelpContentModel()
	var completed = 0
	mac.searchQueryCompleted = { completed += 1 }
	mac.collectionEntityHandler = nil
	mac.updateSearchResults(forText: "battery", identifier: "id")
	expect(completed == 1, "the search completed")
	expect(mac.searchTerm == "battery" && mac.searchIdentifier == "id", "the search is kept")
	let search = mac.searchResultsModel
	expect(search.searchTerm == "battery" && !search.pegasusBackedSearch, "the results model has the term")
	expect(search.topics.isEmpty && search.supportArticles.isEmpty && search.tipsLandingItems.isEmpty, "no results")
	expect(search.deviceExpertResult == nil && search.searchLocation == .unknown, "no answer")
	search.searchLocation = .tip
	expect(search.searchLocation == .tip, "the location that was set")
	expect(mac.deviceItems?.isEmpty == true && mac.featuredTopicItems?.isEmpty == true
		&& mac.tipCollectionItems?.isEmpty == true && mac.allUserGuideItems?.isEmpty == true
		&& mac.tileItems(forCategory: "a")?.isEmpty == true && mac.appCategories?.isEmpty == true, "no tile items")
	expect(mac.mainFeaturedItem == nil && mac.featuredAssetViewModel == nil, "nothing featured")
	expect(mac.tip(forCorrelationIdentifier: "a") == nil && mac.entity(forIdentifier: "a") == nil, "no entity")
	mac.colorSchemeUpdated(.dark, shouldReload: true)
	mac.logTipSearchResult(tip: tip)

	let locations: [SearchLocation] = [.landingPage, .allUserGuidesPage, .searchResultsPage, .tip, .userGuide, .unknown]
	expect(locations.map(\.rawValue) == ["landingPage", "allUserGuidesPage", "searchResultsPage", "tip", "userGuide", "unknown"],
		"raw values")
	expect(LandingTileItem.TileItemType.tipCollection != .userGuide, "item types")

	TipsAnalyticsHelper.shared.currentContentViewedMethod = "link"
	expect(TipsAnalyticsHelper.shared.currentContentViewedMethod == "link", "the method is kept")

	let assets = TPSAssetsInfo()
	let video = DocumentAssetViewModel(document: TPSDocument(), assetsInfo: assets, contentModel: model)
	var players = 0
	let playerSubscription = video.$player.sink { if $0 != nil { players += 1 } }
	video.load()
	video.resetVideo()
	video.replayVideo()
	expect(video.player == nil, "no URL, no player")
	assets.videoURL = URL(fileURLWithPath: "/nonexistent.mov")
	video.load()
	video.load()
	expect(video.player != nil && players == 1, "one player for the caller's URL")

	let message = ContentMessageViewModel(type: .unspecified, additionalContext: nil, defaultMessage: "text")
	let failed = ContentMessageViewModel(error: nil, defaultMessage: nil)
	_ = ContentMessageView(with: message, maxWidth: 100)
	_ = ContentMessageView(with: failed, maxWidth: 100)
	_ = TipsLandingView(currentTip: .constant(nil), collectionIdentifier: nil, tipIdentifier: nil)
	_ = TipView(collection: TPSCollection(), tip: tip, contentModel: model)
	_ = DeviceExpertClientView(response: .constant(nil))
	_ = RemoteImageView(identifier: nil, url: nil, isLoaded: nil)
	_ = RemoteImageView(identifier: "a", url: nil, isLoaded: .constant(false)) { Text("placeholder") }
	_ = RemoteVideoView(viewModel: video, showReplayButtonAtVideoEnd: .constant(false), isImageLoaded: nil)
	_ = Text("a").onTipActionURL { _ in }.onAttributionAction { _ in }.assetContentMode(.fill)
	expect(CGFloat.tipsWindowDefaultHeight > 0, "a window height")

	subscription.cancel()
	playerSubscription.cancel()
	print(failures == 0 ? "OK" : "\(failures) failures")
	exit(failures == 0 ? 0 : 1)
}

MainActor.assumeIsolated { run() }
