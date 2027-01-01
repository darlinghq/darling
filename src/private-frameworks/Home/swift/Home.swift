// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import HomeShims

private struct Unavailable: Error {}

private func stub(_ name: String = #function) {
	NSLog("STUB: Home %@ does nothing", name)
}

public enum NAFutureHelper {
	/// Nothing completes a future here, so there is no result to give.
	public static func continuation<A: AnyObject>(_ future: NAFuture<A>) async throws -> A {
		stub()
		throw Unavailable()
	}

	/// The future never completes and the operation does not run.
	public static func futureOnMainActor<A: AnyObject>(descriptor: String?, with operation: @escaping @MainActor () async throws -> A) -> NAFuture<A> {
		NSLog("STUB: Home futureOnMainActor does not run the operation, its future never completes")
		return NAFuture<A>()
	}
}

extension HFActionSetBuilder {
	public func add(actionBuilder: HFActionBuilder) {
		stub()
	}
}

extension HFAccessoryRepresentable {
	public var containedServices: Set<HMService> {
		stub()
		return []
	}
}
