// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppleMediaServicesShims

// Darling has no Apple Media Services backend: stores the supplied bag without network requests.
public struct PrivateIdentifiersProvider {
	private let bag: AMSBagProtocol

	public init(bag: AMSBagProtocol) async throws {
		self.bag = bag
	}
}
