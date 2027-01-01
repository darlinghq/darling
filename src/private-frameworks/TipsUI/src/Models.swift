// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import AVFoundation
import Combine
import Foundation
import Observation
import TipsCore

private let loadGuess: Void = noteGuess("GUESS: there is no content, so a load has ended as soon as it is asked for")

// Darling has no tips content and asks no service for any: the model is loaded, and every lookup finds nothing.
@Observable
public class TipsContentModel: NSObject {
	private static let sharedModel = TipsContentModel()

	public static func shared() -> Self {
		// Only this class can be the receiver: a subclass outside the module cannot exist.
		sharedModel as! Self
	}

	public static func appActive() {
		sharedModel.finishLoading()
	}

	public private(set) var loading = false
	public private(set) var hasLoaded = true
	public private(set) var lastContentError: NSError?
	public var currentTip: TPSTip?
	public var currentCollection: TPSCollection?
	public var sharedVariantTip: TPSTip?
	public var pendingSharedVariantID: String?
	public var shouldDisplaySharedVariant = false
	public let contentDidUpdate = PassthroughSubject<Void, Never>()

	public func updateContent(alwaysShowIntro: Bool) {
		finishLoading()
	}

	public func collection(forTipIdentifier identifier: String?) -> TPSCollection? { nil }
	public func collection(forCollectionIdentifier identifier: String?) -> TPSCollection? { nil }
	public func tip(forIdentifier identifier: String?) -> TPSTip? { nil }
	public func tips(forCollectionIdentifier identifier: String?) -> [TPSTip]? { nil }

	// Later, so a caller that subscribes after asking still hears of it.
	private func finishLoading() {
		_ = loadGuess
		DispatchQueue.main.async { self.contentDidUpdate.send() }
	}
}

// Records nothing and sends nothing; it only keeps what the caller sets.
public class TipsAnalyticsHelper {
	public static let shared = TipsAnalyticsHelper()

	public var currentContentViewedMethod = ""
}

// No instance reaches a caller: MacHelpContentModel has no featured asset, as there is no content.
public class DocumentAssetViewModel: ObservableObject {
	@Published public var player: AVPlayer?

	public func load() {}
	public func resetVideo() {}
	public func replayVideo() {}
}
