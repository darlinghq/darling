// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The services of the Games app. There is no server, no account and no store behind any of them.

import AVFoundation
import AppKit
import AppState
import AppleMediaServices
import Combine
import Foundation
import GameServices
import JetEngine
import Observation
import SwiftUI
import _JetEngine_SwiftUI
import GameStoreKitShims
import JetEngineShims

public func localizedString(_ key: String, comment: String) -> String {
	Bundle.currentStoreKit.localizedString(forKey: key, value: nil, table: nil)
}

extension Bundle {
	private final class Anchor {}

	public static var currentStoreKit: Bundle { Bundle(for: Anchor.self) }
}

extension UserDefaults {
	// Our own keys.
	private static let launchCountKey = "GameStoreKit.appLaunchCount"
	private static let lastLaunchKey = "GameStoreKit.appLastLaunchDate"

	public func registerGamesDefaults() {
		register([UserDefaults.launchCountKey: 0])
	}

	public var appLaunchCount: Int {
		get { integer(forKey: UserDefaults.launchCountKey) }
		set { set(newValue, forKey: UserDefaults.launchCountKey) }
	}

	public var appLastLaunchDate: Date? {
		get { object(forKey: UserDefaults.lastLaunchKey) as? Date }
		set { set(newValue, forKey: UserDefaults.lastLaunchKey) }
	}
}

extension AVAudioSession {
	// macOS programs have no audio session to set; the caller still goes on.
	public static func set(
		category: AVAudioSession.Category, mode: AVAudioSession.Mode, options: AVAudioSession.CategoryOptions,
		completion: (() -> Void)?
	) {
		logStub("AVAudioSession.set(category:mode:options:completion:)")
		if let completion = completion {
			DispatchQueue.main.async(execute: completion)
		}
	}
}

extension Bag {
	public var metricsTopic: String {
		logStub("Bag.metricsTopic")
		return ""
	}

	// The key's spelling is ours: no bag is ever loaded.
	public static var tabsKey: AMSBagKey {
		logStub("Bag.tabsKey")
		return AMSBagKey(rawValue: "tabs")
	}
}

public final class ASKBagContract {
	init() {}

	public var offlineModeHideTabsDisabled: Bool {
		logStub("ASKBagContract.offlineModeHideTabsDisabled")
		return false
	}

	public var gamesQuickActionsMetricsDisabled: Bool {
		logStub("ASKBagContract.gamesQuickActionsMetricsDisabled")
		return false
	}
}

// Nothing is monitored. Neither online nor offline is claimed: unknown is our own case.
public final class NetworkConnectionMonitor {
	public enum ConnectionState: Equatable {
		case offline
		case unknown
	}

	public init(bagContract: ASKBagContract) {
		logStub("NetworkConnectionMonitor")
	}

	public var connectionStateObservationIgnored: ConnectionState { .unknown }
	public var hasEverBeenConfirmedOnlineObservationIgnored: Bool { false }
}

// The app data sources report no state, as those of AppState do. Both protocols are class bound on macOS
// (PROVENANCE.md).
public protocol AppStateDataSourceProtocol: AnyObject {}
public protocol AppStateController: AnyObject {}

public protocol AppStateControllerFactory {
	func makeAppStateController(objectGraph: BaseObjectGraph) -> AppStateController
}

public final class PurchaseHistoryAppStateDataSource: AppStateDataSourceProtocol {
	public init(asPartOf graph: BaseObjectGraph) {
		logStub("PurchaseHistoryAppStateDataSource")
	}
}

public final class RemotePersonalizationAppStateDataSource: AppStateDataSourceProtocol {
	public init(asPartOf graph: BaseObjectGraph) {
		logStub("RemotePersonalizationAppStateDataSource")
	}
}

public struct ModernAppStateDataSource: AppStateDataSource {
	public init(_ source: AppStateDataSourceProtocol, isIncremental: Bool, supportedAppKinds: [AppState.App.Kind]) {
		logStub("ModernAppStateDataSource")
	}
}

private final class IdleAppStateController: AppStateController {}

public func makeModernAppStateController(
	deviceAppFetcher: DeviceAppFetcher, updateRegistry: UpdateRegistry, dataSources: [AppStateDataSource],
	purchaseHistoryDataSource: PurchaseHistoryAppStateDataSource?
) -> AppStateController {
	logStub("makeModernAppStateController")
	return IdleAppStateController()
}

// A Commerce has no store: only what the caller sets is kept.
public class Commerce {
	public weak var rootViewController: NSViewController?

	init() {}
}

public final class ArcadeSubscription {
	init() {}
}

public final class LocalPlayerProvider {
	let current: Player
	let gameServices: GameServiceRootProtocol
	let arcadeSubscription: ArcadeSubscription?

	public init(current: Player, gameServices: GameServiceRootProtocol, arcadeSubscription: ArcadeSubscription?) {
		self.current = current
		self.gameServices = gameServices
		self.arcadeSubscription = arcadeSubscription
	}
}

public final class GameCenter {
	init() {}

	// There is no Game Center UI to warn about.
	public static func notifyWillLaunchGameCenterUI() async {
		logStub("GameCenter.notifyWillLaunchGameCenterUI")
	}
}

public final class GamesSettings {
	let shareGameActivityToggle: Bool
	let shareGameActivityDisabled: Bool

	public init(shareGameActivityToggle: Bool, shareGameActivityDisabled: Bool) {
		self.shareGameActivityToggle = shareGameActivityToggle
		self.shareGameActivityDisabled = shareGameActivityDisabled
	}
}

// Which welcome steps were done, as the caller says it. Nothing is recorded or looked up here.
public final class ImpedimentFlowDestinationStates {
	let completed: (welcome: Bool, crossUse: Bool, profile: Bool)
	let lastPlayer: Ref<any GameServices.Player>?
	let lastDSID: Int?

	public init(
		completedWelcome: Bool, completedCrossUse: Bool, completedProfileCreation: Bool,
		lastRecordedSignedInPlayer: Ref<any GameServices.Player>?, lastRecordedSignedInAppStoreDSID: Int?
	) {
		completed = (completedWelcome, completedCrossUse, completedProfileCreation)
		lastPlayer = lastRecordedSignedInPlayer
		lastDSID = lastRecordedSignedInAppStoreDSID
	}
}

public final class ArtworkLoader: ObservableObject {
	init() {}
}

public final class ArtworkLoaderURLSession {
	init() {}
}

public enum GamesMapEventHelper {
	// Nothing is sent, so the caller is told so.
	public static func postGamesMapEvent(
		provider: PrivateIdentifiersProvider, canonicalID: String, actionType: String, hostAppBundleId: String
	) async throws {
		logStub("GamesMapEventHelper.postGamesMapEvent")
		throw Unavailable(what: "Posting a games map event")
	}
}

public enum MoltresTint {
	public static var selectiveAccent: Color { .accentColor }
}

public enum MoltresTips {
	public static func setup(shouldReset: Bool) {
		logStub("MoltresTips.setup")
	}
}

public enum VFX3DChicletDefaults {
	public static func setDefaults() {
		logStub("VFX3DChicletDefaults.setDefaults")
	}
}

extension String {
	// Our own identifiers.
	public static var debugMetricsWindowId: String { "GameStoreKit.debugMetrics" }
	public static var gameControllerInputHUDWindowId: String { "GameStoreKit.gameControllerInputHUD" }
}
