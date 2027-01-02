// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import Foundation

// An intent that runs fails: there is no stock service, and no watchlist to change.
private struct StocksUnavailableError: LocalizedError {
	var errorDescription: String? { "Stock data is not available." }
}

// GUESS: the intents' titles, and that their parameters are not declared to the system.
public struct OpenSymbolIntent: AppIntent {
	public static var title: LocalizedStringResource { "Open Symbol" }

	public var target: SymbolEntity

	public init() {
		target = SymbolEntity(from: Stock(symbol: ""))
	}

	public func perform() async throws -> some IntentResult {
		throw StocksUnavailableError()
		return .result()
	}
}

public struct OpenWatchlistIntent: AppIntent {
	public static var title: LocalizedStringResource { "Open Watchlist" }

	public private(set) var target: WatchlistEntity

	public init() {
		target = WatchlistEntity(id: "")
	}

	public func perform() async throws -> some IntentResult {
		throw StocksUnavailableError()
		return .result()
	}
}

public struct OpenBusinessNewsIntent: AppIntent {
	public static var title: LocalizedStringResource { "Open Business News" }

	public init() {}

	public func perform() async throws -> some IntentResult {
		throw StocksUnavailableError()
		return .result()
	}
}

// Named only as what two cases of StocksIntentType carry.
public struct AddSymbolToWatchlistIntent {}

public struct DeleteSymbolFromWatchlistIntent {}

public enum StocksIntentType {
	case openSymbol(OpenSymbolIntent)
	case openWatchlist(OpenWatchlistIntent)
	case openBusinessNews
	case addSymbolToWatchlist(AddSymbolToWatchlistIntent)
	case deleteSymbolFromWatchlist(DeleteSymbolFromWatchlistIntent)
}
