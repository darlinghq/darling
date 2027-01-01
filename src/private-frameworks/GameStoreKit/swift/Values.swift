// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Value types and enumerations. The names give neither raw values nor the order of cases: those are ours.

import Foundation
import GameServices
import JetEngine

// release is not an imported case: a build needs an answer, and this is a released one.
public enum GSKBuildType {
	case release
	case debug
	case `internal`
	case convergence

	public init() { self = .release }

	public func isAny(of types: [GSKBuildType]) -> Bool { types.contains(self) }
}

public enum BackgroundThemeStyle {
	case system
}

public enum FlowOrigin {
	case inapp
}

public enum FlowPage {
	case games
}

public enum FlowAnimationBehavior {
	case infer
}

public enum FlowPresentationContext {
	case infer
}

// No case is imported.
public enum EditorialPageKey: Hashable {}

public enum FlowDestination {}

public struct ASKBootstrapV2 {
	public enum TargetType {
		case app
	}
}

public struct BagOfflinePolicy {
	public static var standard: BagOfflinePolicy { BagOfflinePolicy() }
}

public struct BoolSettingKey {
	public let rawValue: String

	public static var showArcadeTab: BoolSettingKey { BoolSettingKey(rawValue: "showArcadeTab") }
	public static var mockPlayNowFeed: BoolSettingKey { BoolSettingKey(rawValue: "mockPlayNowFeed") }
}

// Class bound or not is not known: not, as structures could conform.
public protocol DebugSettingsProvider {
	func isEnabled(debugSetting: BoolSettingKey) -> Bool
}

public struct Player {
	public let playerID: String

	public var id: String { playerID }
}

public struct PlayerID {
	private let value: String

	public init(playerID: String) {
		value = playerID
	}
}

public struct ReferrerData {
	public enum Kind: Equatable {
		case appStore
		case unspecified

		// Which activity or URL means the App Store is not known, so none is said to.
		public init(userActivity: NSUserActivity, url: URL?, refApp: String?) {
			logStub("ReferrerData.Kind(userActivity:url:refApp:)")
			self = .unspecified
		}

		public static func == (lhs: Kind, rhs: Kind) -> Bool {
			switch (lhs, rhs) {
			case (.appStore, .appStore), (.unspecified, .unspecified): return true
			default: return false
			}
		}
	}

	let url: URL
	let refApp: String?
	let refUrl: String?
	let kind: Kind
}

public struct AppStoreDeepLink {
	public let referral: ReferrerData

	public init(url: URL, refApp: String?, refUrl: String?, refKind: ReferrerData.Kind) {
		referral = ReferrerData(url: url, refApp: refApp, refUrl: refUrl, kind: refKind)
	}

	// How a referring bundle identifier maps to a source application is not known.
	public static func sourceApplicationFromRefBundleID(url: URL, refBundleID: String) -> String? {
		logStub("AppStoreDeepLink.sourceApplicationFromRefBundleID")
		return nil
	}
}

public struct StoreTab {
	public enum Identifier: Equatable {
		case arcade
		case search
		// The tabs that are imported as static members and not as cases. This case is ours.
		case other(String)

		public static var playNow: Identifier { .other("playNow") }
		public static var playTogether: Identifier { .other("playTogether") }
		public static var library: Identifier { .other("library") }

		public var rawValue: String {
			switch self {
			case .arcade: return "arcade"
			case .search: return "search"
			case .other(let name): return name
			}
		}

		// The page a tab leads to is the store's to say.
		public func gamesTabDestination(player: Player, asPartOf graph: BaseObjectGraph) -> FlowDestination? {
			logStub("StoreTab.Identifier.gamesTabDestination")
			return nil
		}
	}

	public let identifier: Identifier
	public let tabTitleText: String?
	public let tabImageName: String?

	public init(
		identifier: Identifier, url: URL?, title: String?, imageIdentifier: String?, pageContext: String?,
		editorialPageUrls: [EditorialPageKey: URL]
	) {
		self.identifier = identifier
		tabTitleText = title
		tabImageName = imageIdentifier
	}

	// Nothing measures actions.
	public func actionMetrics(at index: Int, topic: String) -> ActionMetrics {
		logStub("StoreTab.actionMetrics")
		return .notInstrumented
	}
}

public struct ImpedimentFlowConfig {
	public enum UseCase {
		case moltres
	}

	let useCase: UseCase
	let suppressImpediments: Bool

	public init(useCase: UseCase, suppressImpediments: Bool) {
		self.useCase = useCase
		self.suppressImpediments = suppressImpediments
	}
}
