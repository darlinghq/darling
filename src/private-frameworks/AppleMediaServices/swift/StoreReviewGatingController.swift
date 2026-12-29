// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppleMediaServicesShims

/// Decides whether an application may ask for a store review.
// Darling has no store to review in, so the answer is always no and there is nothing to record. The bag is not read:
// Darling downloads none.
public final class StoreReviewGatingController {
	// GUESS: the values of the two names are not documented; these are our own.
	public static var defaultBagProfileName: String { "StoreReviewGating" }
	public static var defaultBagProfileVersion: String { "1" }

	public init(bag: AMSBagProtocol) {}

	public func canPrompt() async -> Bool { false }

	public func didPrompt() async {}

	public func didEnterForeground() async {}
}
