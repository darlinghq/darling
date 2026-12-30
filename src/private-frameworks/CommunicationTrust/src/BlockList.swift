// SPDX-License-Identifier: GPL-3.0-or-later

import LiveCommunicationKit

/// The people that the user blocked. Darling has no such list, so nobody is blocked.
public final class BlockList {
	public static let shared = BlockList()

	public func areHandlesBlocked(_ handles: Set<Handle>) async throws -> [Handle: Bool] {
		Dictionary(uniqueKeysWithValues: handles.map { ($0, false) })
	}
}
