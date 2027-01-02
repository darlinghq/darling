// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The services this framework can give an application, and how it finds them. There is no stock service, so
// each of them has nothing to report.

import AppIntents
import TeaFoundation

// GUESS: which objects provide the services, and that each is shared by all containers of a pool.
private struct UnconfiguredManager: AppConfigurationManagerType {
	var appConfiguration: AppConfiguration { AppConfiguration() }
}

private struct StockMetadata: StockMetadataManagerType {}

// Observers are not kept: there is never a change to tell them of.
private struct EmptyWatchlistManager: WatchlistManagerType {
	func addObserver(_ observer: any WatchlistManagerObserver) {}
}

private struct EmptyPriceDataManager: StockPriceDataManagerType {
	func addWidgetObserver(_ observer: any StockPriceDataManagerObserver) {}
}

// GUESS: a poll with nothing to ask succeeds, as there are no changes.
private struct IdlePollingService: PrivateDataPollingServiceType {
	func pollForChangesIfNeeded() -> Promise<Void> { Promise(value: ()) }
}

// The imports point to construction by the client, which allocates with the size it knows, so add no stored
// property without care.
public final class Assembly: AssemblyType, BundleAssemblyType {
	public init() {}

	public func load(in container: ProxyContainer) {
		let registrations = container.public
		registrations.register((any AppConfigurationManagerType).self, name: nil) { _ in UnconfiguredManager() }.inScope(.singleton)
		registrations.register((any StockMetadataManagerType).self, name: nil) { _ in StockMetadata() }.inScope(.singleton)
		registrations.register((any WatchlistManagerType).self, name: nil) { _ in EmptyWatchlistManager() }.inScope(.singleton)
		registrations.register((any StockPriceDataManagerType).self, name: nil) { _ in EmptyPriceDataManager() }.inScope(.singleton)
		registrations.register((any PrivateDataPollingServiceType).self, name: nil) { _ in IdlePollingService() }.inScope(.singleton)
	}
}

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
