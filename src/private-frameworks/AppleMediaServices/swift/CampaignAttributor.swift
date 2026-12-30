// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import AppleMediaServicesShims

/// Resolves campaign attribution metadata on media and store URLs.
// Darling has no remote store attribution service, so processURL preserves the
// input URL (and strips known marketing query parameters when ignoreMarketing
// is true; GUESS).
public final class CampaignAttributor {
	private static let marketingQueryKeys: Set<String> = [
		"at", "ct", "itscg", "itsct", "mt", "pt",
	]

	public let appBag: AMSBagProtocol

	public init(appBag: AMSBagProtocol) {
		self.appBag = appBag
	}

	public func processURL(_ url: URL, ignoreMarketing: Bool) async -> URL? {
		guard ignoreMarketing,
			var components = URLComponents(url: url, resolvingAgainstBaseURL: true),
			let items = components.percentEncodedQueryItems,
			!items.isEmpty else {
			return url
		}
		let filtered = items.filter { item in
			let decodedName = (item.name.removingPercentEncoding ?? item.name).lowercased()
			return !Self.marketingQueryKeys.contains(decodedName)
		}
		if filtered.count == items.count {
			return url
		}
		components.percentEncodedQueryItems = filtered.isEmpty ? nil : filtered
		return components.url ?? url
	}
}
