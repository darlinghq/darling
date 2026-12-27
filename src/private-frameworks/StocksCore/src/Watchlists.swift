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

public protocol StockMetadataManagerType {}

public protocol WatchlistManagerType {
	func addObserver(_ observer: any WatchlistManagerObserver)
}

extension WatchlistManagerType {
	// GUESS: the active watchlist never changes, so subscribers receive nothing.
	public var activeWatchlistChanges: Publishers.RemoveDuplicates<Publishers.Drop<CurrentValueSubject<Watchlist, Never>>> {
		CurrentValueSubject<Watchlist, Never>(Watchlist()).dropFirst().removeDuplicates()
	}
}

// GUESS: both observer protocols are class-bound.
public protocol WatchlistManagerObserver: AnyObject {
	func watchlistManager(_ manager: any WatchlistManagerType, observedChanges: WatchlistDiff, in watchlist: Watchlist)
	func watchlistManagerWatchlistsDidChange(_ manager: any WatchlistManagerType)
}

extension WatchlistManagerObserver {
	public func watchlistManagerWatchlistsDidChange(_ manager: any WatchlistManagerType) {}
}

public protocol StockPriceDataManagerType {
	func addWidgetObserver(_ observer: any StockPriceDataManagerObserver)
}

public protocol StockPriceDataManagerObserver: AnyObject {
	func stockPriceDataManager(_ manager: any StockPriceDataManagerType, didUpdatePriceData priceData: StockPriceData)
}
