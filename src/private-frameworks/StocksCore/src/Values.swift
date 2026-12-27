// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Clean-room StocksCore.framework. There is no public documentation: the types and signatures come from the
// names that applications import. Darling has no stock service, so there is no data. Behavior and values
// that the names do not give are marked GUESS.

import Foundation
import os

// GUESS: the directory and group names, taken from the names of the symbols.
private func libraryDirectory(_ path: String) -> URL {
	FileManager.default.urls(for: .libraryDirectory, in: .userDomainMask)[0].appendingPathComponent(path)
}

public struct Caches {
	public struct Charts {
		public static var location: String { libraryDirectory("Caches/StocksCore/Charts").path }
	}

	public struct Shared {
		public static var location: String { libraryDirectory("Caches/StocksCore/Shared").path }
	}

	public struct Default {
		public static var location: String { libraryDirectory("Caches/StocksCore/Default").path }
	}
}

public struct Account {
	// GUESS: empty, as there is no store account.
	public static var storefrontID: String { "" }
}

public final class AppGroup {
	private let name: String

	private init(name: String) {
		self.name = name
	}

	public static var stocks: AppGroup { AppGroup(name: "stocks") }

	public var containerURL: URL {
		let url = libraryDirectory("Group Containers/\(name)")
		// A directory that cannot be made shows as an error of the caller's first write into it.
		try? FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
		return url
	}
}

// GUESS: no configuration service answers, so nothing is denied and no state is restored.
public struct AppConfiguration {
	public var analyticsDenylistDescriptorsSeed: [String] { [] }
	public var analyticsDenylistDescriptorsPublic: [String] { [] }
	public var analyticsDenylistDescriptorsInternal: [String] { [] }
	public var stateRestorationAllowedTimeWindow: Double { 0 }
}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol AppConfigurationManagerType {
	var appConfiguration: AppConfiguration { get }
}

// Applications also call pollForChangesIfNeeded(). It returns a TeaFoundation.Promise, which Darling lacks.
// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol PrivateDataPollingServiceType {}

// The imports point to construction by the client, which allocates with the size it knows, so add no stored
// property without care. Its conformance to TeaFoundation.BundleAssemblyType is missing with that protocol.
public final class Assembly {
	public init() {}
}

extension Logger {
	// GUESS: the subsystem and category.
	public static var appIntents: Logger { Logger(subsystem: "StocksCore", category: "appIntents") }
}

extension NSNotificationName {
	// GUESS: the value, taken from the name of the symbol. Nothing here posts it: there is no shared cache.
	public static var stocksDidClearSharedCache: NSNotificationName { NSNotificationName("stocksDidClearSharedCache") }
}
