// GameStoreKit: the values it keeps and what it answers where there is no service. Exits 0 when every check passes.
// Build against Darling's modules, as the framework is built: swiftc -I <dir of GameStoreKit.swiftmodule> gamestorekit.swift
import Dispatch
import Foundation
import GameStoreKit
import JetEngine

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

// The sizes that macOS gives: a caller built for a class bound protocol passes two words, another one five.
check(MemoryLayout<any AppStateController>.size == 16, "AppStateController is class bound")
check(MemoryLayout<any AppStateDataSourceProtocol>.size == 16, "AppStateDataSourceProtocol is class bound")
check(MemoryLayout<any DebugSettingsProvider>.size == 40, "DebugSettingsProvider is not class bound")
check(MemoryLayout<any AppStateControllerFactory>.size == 40, "AppStateControllerFactory is not class bound")

check(GSKBuildType().isAny(of: [.release]), "a released build")
check(!GSKBuildType().isAny(of: [.debug, .internal, .convergence]), "not a debug build")

check(StoreTab.Identifier.arcade != StoreTab.Identifier.search, "tabs differ")
check(StoreTab.Identifier.playNow == StoreTab.Identifier.playNow, "a static tab equals itself")
check(StoreTab.Identifier.playNow != StoreTab.Identifier.library, "static tabs differ")
let tab = StoreTab(
	identifier: .arcade, url: nil, title: "A title", imageIdentifier: "an-image", pageContext: nil, editorialPageUrls: [:])
check(tab.identifier == .arcade && tab.tabTitleText == "A title" && tab.tabImageName == "an-image", "a tab keeps its values")

let defaults = UserDefaults(suiteName: "org.darlinghq.tests.gamestorekit")!
defaults.removePersistentDomain(forName: "org.darlinghq.tests.gamestorekit")
defaults.registerGamesDefaults()
check(defaults.appLaunchCount == 0, "no launch yet")
defaults.appLaunchCount += 1
check(defaults.appLaunchCount == 1, "a launch is counted")
let launched = Date(timeIntervalSinceReferenceDate: 1000)
defaults.appLastLaunchDate = launched
check(defaults.appLastLaunchDate == launched, "the launch date is kept")
defaults.removePersistentDomain(forName: "org.darlinghq.tests.gamestorekit")

var link = DeepLink()
check(link.referrerKind == nil, "no referrer kind")
link.referrerKind = .appStore
check(link.referrerKind == .appStore, "the referrer kind is kept")

let url = URL(string: "games://example")!
let deepLink = AppStoreDeepLink(url: url, refApp: "an.app", refUrl: nil, refKind: .unspecified)
_ = deepLink.referral
check(AppStoreDeepLink.sourceApplicationFromRefBundleID(url: url, refBundleID: "an.app") == nil, "no source application")

check(localizedString("A key", comment: "") == "A key", "a string without a table is its key")
check(AppDeepLinkManager.shared.pendingDeepLink == nil, "no link is pending")
check(!AppDeepLinkManager.shared.pendingUserActivity(NSUserActivity(activityType: "a")), "an activity is not taken")

let done = DispatchSemaphore(value: 0)
Task {
	check(!(await AppDeepLinkManager.shared.handleDeepLink()), "no link is handled")
	do {
		_ = try await GameObjectGraphBuilder.intentDispatcher()
		check(false, "the intent dispatcher throws")
	} catch {
		check(true, "the intent dispatcher throws")
	}
	done.signal()
}
done.wait()
exit(failures == 0 ? 0 : 1)
