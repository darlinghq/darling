// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import TeaFoundation

private struct UnregisteredService: Error, CustomStringConvertible {
	let type: Any.Type

	var description: String { "StocksCore: the resolver has no \(type)" }
}

extension AppDependencyManager {
	// GUESS: the intents here read no dependency, so which ones are meant is not known. These are the services
	// of this framework that an intent about symbols and watchlists can use. Each is resolved when an intent first reads it,
	// and one that the resolver does not have then stops the application.
	public func addStocksDependencies(using resolver: @escaping () async -> any ResolverType) {
		add((any StockMetadataManagerType).self, using: resolver)
		add((any WatchlistManagerType).self, using: resolver)
		add((any StockPriceDataManagerType).self, using: resolver)
	}

	private func add<Service: Sendable>(_ type: Service.Type, using resolver: @escaping () async -> any ResolverType) {
		// The imported name takes a function that is not Sendable.
		nonisolated(unsafe) let resolver = resolver
		let make: () async throws -> Service = {
			guard let service = await resolver().resolve(type) else {
				throw UnregisteredService(type: type)
			}
			return service
		}
		add(dependency: make)
	}
}
