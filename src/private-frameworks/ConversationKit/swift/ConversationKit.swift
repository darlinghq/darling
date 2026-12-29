// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: no requirement is known.
public protocol PowerSaverManaging: AnyObject {}

public protocol PowerSaverObserver {
	func update(with manager: any PowerSaverManaging)
}

extension NSNotificationName {
	// GUESS: the text of the name; it only has to be the same for everybody who uses this constant.
	public static var showAddPeople: NSNotificationName { NSNotificationName("ConversationKitShowAddPeople") }
}

// GUESS: no requirement is known.
public protocol SpamModelable {}

// GUESS: trivial POD padding so an instance is 56 bytes (align 8) as measured on macOS 26 without risking a
// non-trivial deinit on bytes written by callers that allocate directly via ReportSpamManagerCN.
open class ReportSpamManager {
	private var storage: (UInt64, UInt64, UInt64, UInt64, UInt64) = (0, 0, 0, 0, 0)

	public init() {}

	/// Darling has nobody to report a call to.
	public final func reportFaceTimeCallSpam<Call: SpamModelable>(call: Call) {
		NSLog("STUB: ConversationKit.ReportSpamManager.reportFaceTimeCallSpam reports nothing")
	}
}

/// Stub: loads no recents suggestions (not yet measured on macOS 26).
public final class RecentsListSuggestionFetcher {
	public static let shared = RecentsListSuggestionFetcher()

	private init() {}

	public func startLoading() {
		NSLog("STUB: ConversationKit.RecentsListSuggestionFetcher.startLoading does nothing")
	}
}

/// Stub: feature flags default to disabled (GUESS, not yet measured on macOS 26).
public final class Features {
	public static let shared = Features()

	private init() {}

	public var lvmEverywhereEnabled: Bool { false }
	public var isFaceTimeLaunchPageEnabled: Bool { false }
}
