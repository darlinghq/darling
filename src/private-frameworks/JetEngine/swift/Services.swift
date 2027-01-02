// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import JetEngineShims

public struct JSONObject {
	let value: Any?

	public init(wrapping value: Any?) {
		self.value = value
	}
}

/// What automation would read from a view. Nothing imported reads it, so nothing is kept.
public struct AutomationSemantics {
	public static func page(name: String, id: Any?) -> AutomationSemantics { AutomationSemantics() }

	public static func shelf(_ name: String, id: Any?, parentId: Any?) -> AutomationSemantics { AutomationSemantics() }

	public static func shelfItemSubComponent(itemKind: String, id: Any?, parentId: Any?) -> AutomationSemantics {
		AutomationSemantics()
	}

	public static func productPage(elementName: String, id: Any?, parentId: Any?) -> AutomationSemantics {
		AutomationSemantics()
	}

	public static func onboarding(elementName: String, id: Any?, parentId: Any?) -> AutomationSemantics {
		AutomationSemantics()
	}

	public func attribute(key: String, value: Any?) -> AutomationSemantics { self }
}

/// The server's configuration. There is no server, so it is always expired.
public struct Bag {
	public struct Profile {
		let name: String
		let version: String

		public init(name: String, version: String) {
			self.name = name
			self.version = version
		}
	}

	public let amsBag: AMSBagProtocol

	public init(amsBag: AMSBagProtocol) {
		self.amsBag = amsBag
	}

	public var isExpired: Bool { true }
}

@dynamicMemberLookup
public struct Account {
	private let account: ACAccount

	public subscript<Member>(dynamicMember path: KeyPath<ACAccount, Member>) -> Member {
		account[keyPath: path]
	}
}

extension ACAccountStore {
	/// Nobody is signed in: there is no account service.
	public var activeAccount: Account? { nil }
}
