// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import ConversationKitShims
import Foundation
import UIKit

// GUESS: no requirement is known.
public protocol PowerSaverManaging: AnyObject {}

public protocol PowerSaverObserver {
	func update(with manager: any PowerSaverManaging)
}

extension NSNotification.Name {
	// GUESS: the text of the name; it only has to be the same for everybody who uses this constant.
	public static var showAddPeople: NSNotification.Name { NSNotification.Name("ConversationKitShowAddPeople") }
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

// GUESS: class-bound protocol with no known requirements (not yet measured on macOS 26).
public protocol VideoStatusProviding: AnyObject {}

/// Stub: tracks no video status (GUESS: NSObject subclass, not yet measured on macOS 26).
public final class VideoStatusProvider: NSObject, VideoStatusProviding {
	public init(callCenter: TUCallCenter) {
		_ = callCenter
		super.init()
		NSLog("STUB: ConversationKit.VideoStatusProvider.init(callCenter:) does nothing")
	}
}

// GUESS: class-bound protocol (not yet measured on macOS 26).
public protocol CallControlsFullScreenStatusViewing: AnyObject {
	func update(statusLayoutGuide: UILayoutGuide)
}

/// Stub: empty full-screen call status view (GUESS: UIView subclass, not yet measured on macOS 26).
open class CallControlsFullScreenStatusView: UIView, CallControlsFullScreenStatusViewing {
	open func update(statusLayoutGuide: UILayoutGuide) {
		_ = statusLayoutGuide
		NSLog("STUB: ConversationKit.CallControlsFullScreenStatusView.update(statusLayoutGuide:) does nothing")
	}
}

/// Stub: full-screen call status view model (GUESS: NSObject subclass with weak view reference, not yet measured on macOS 26).
public final class CallControlsFullScreenStatusViewModel: NSObject {
	public weak var view: (any CallControlsFullScreenStatusViewing)?

	public init(powerSaverManager: any PowerSaverManaging, videoStatusProvider: (any VideoStatusProviding)?) {
		_ = powerSaverManager
		_ = videoStatusProvider
		super.init()
		NSLog("STUB: ConversationKit.CallControlsFullScreenStatusViewModel.init does nothing")
	}

	public func startObservingStatesIfNeeded() {
		NSLog("STUB: ConversationKit.CallControlsFullScreenStatusViewModel.startObservingStatesIfNeeded does nothing")
	}
}

/// Stub: empty call buttons stack view controller (GUESS: UIViewController subclass, not yet measured on macOS 26).
public final class ButtonsStackViewController: UIViewController {
	public init(
		isFrontFacingOrExternal: @escaping (AVCaptureDevice) -> Bool,
		updateVideoLayers: @escaping (AVCaptureDevicePosition) -> Void
	) {
		_ = isFrontFacingOrExternal
		_ = updateVideoLayers
		super.init(nibName: nil, bundle: nil)
		NSLog("STUB: ConversationKit.ButtonsStackViewController.init does nothing")
	}

	@available(*, unavailable)
	public required init?(coder: NSCoder) {
		fatalError("init(coder:) is not implemented")
	}
}
