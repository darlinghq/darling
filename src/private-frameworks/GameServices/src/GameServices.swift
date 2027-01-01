// SPDX-License-Identifier: GPL-3.0-or-later

public protocol GameServiceRootProtocol {}

public protocol Player {}

public struct Ref<Element> {
	public let internalID: String
}

extension Ref where Element == any Player {
	public init(internalID: String) {
		self.internalID = internalID
	}
}
