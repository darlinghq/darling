// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine

// GUESS: the case. No name of one is imported.
public enum PriceChangeDisplay: Equatable {
	case percentage
}

// Only what the names need: without a stock service nothing fills these in.
public struct Stock {
	let symbol: String

	public init(from entity: SymbolEntity) {
		symbol = entity.symbol
	}

	init(symbol: String) {
		self.symbol = symbol
	}
}

public struct SymbolEntity: Sendable {
	let symbol: String

	public init(from stock: Stock) {
		symbol = stock.symbol
	}
}

public struct Watchlist: Equatable {
	public var displayState: PriceChangeDisplay { .percentage }
}

public struct WatchlistEntity: Sendable {
	public let id: String
}

public struct WatchlistDiff {}

public struct StockPriceData {}

// GUESS: the three manager protocols are Sendable, so that they can be dependencies of intents.

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol StockMetadataManagerType: Sendable {}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol WatchlistManagerType: Sendable {
	func addObserver(_ observer: any WatchlistManagerObserver)
}

extension WatchlistManagerType {
	// GUESS: the active watchlist never changes, so subscribers receive nothing.
	public var activeWatchlistChanges: Publishers.RemoveDuplicates<Publishers.Drop<CurrentValueSubject<Watchlist, Never>>> {
		CurrentValueSubject<Watchlist, Never>(Watchlist()).dropFirst().removeDuplicates()
	}
}

// GUESS: class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol WatchlistManagerObserver: AnyObject {
	func watchlistManager(_ manager: any WatchlistManagerType, observedChanges: WatchlistDiff, in watchlist: Watchlist)
	func watchlistManagerWatchlistsDidChange(_ manager: any WatchlistManagerType)
}

extension WatchlistManagerObserver {
	public func watchlistManagerWatchlistsDidChange(_ manager: any WatchlistManagerType) {}
}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol StockPriceDataManagerType: Sendable {
	func addWidgetObserver(_ observer: any StockPriceDataManagerObserver)
}

// GUESS: class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol StockPriceDataManagerObserver: AnyObject {
	func stockPriceDataManager(_ manager: any StockPriceDataManagerType, didUpdatePriceData priceData: StockPriceData)
}
