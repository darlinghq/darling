// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Foundation
import os

private let subsystem = "org.darlinghq.TipsCore"

// A global constant is initialised once, so each of these is logged once.
private func noteGuess(_ text: StaticString) {
	os_log(text, log: OSLog(subsystem: subsystem, category: "guess"), type: .default)
}
private let actionGuess: Void = noteGuess("GUESS: URL.action reads nothing from the link")
private let articleGuess: Void = noteGuess("GUESS: no query item is added to mark a support article")
private let headerlessGuess: Void = noteGuess("GUESS: the name and value of the headerless query item are made up")

public struct TipsLog {
	let logger = Logger(subsystem: subsystem, category: "default")

	public static var `default`: TipsLog { TipsLog() }
}

private func write(_ message: String, to log: TipsLog, type: OSLogType) {
	message.withCString { os_log("%{public}s", log: log.logger.logObject, type: type, $0) }
}

public func log(_ log: TipsLog, _ message: String) {
	write(message, to: log, type: .default)
}

// Not .debug: Darling drops those messages unless OS_ACTIVITY_MODE=debug is set.
public func logDebug(_ log: TipsLog, _ message: String) {
	write(message, to: log, type: .info)
}

extension URL {
	public enum TipSchemeAction {
		case open(String?, String?, String?)
	}

	// GUESS: which links carry what is not known, so every link just opens Tips.
	public var action: TipSchemeAction {
		_ = actionGuess
		return .open(nil, nil, nil)
	}

	public func hasQueryParams(queryItems: [URLQueryItem]) -> Bool {
		let present = URLComponents(url: self, resolvingAgainstBaseURL: true)?.queryItems ?? []
		return queryItems.allSatisfy { present.contains($0) }
	}

	// GUESS: the query item that marks a support article is not known.
	public func appendingSupportArticleQueryParam() -> URL {
		_ = articleGuess
		return self
	}
}

extension URLQueryItem {
	// GUESS: name and value.
	public static var headerlessDisplayMode: URLQueryItem {
		_ = headerlessGuess
		return URLQueryItem(name: "headerlessDisplayMode", value: "true")
	}
}

// Darling has no Tips content and nothing here creates these objects. A `let` or a
// `var` picks between a direct getter and a dispatch thunk, as the app imports them.
public class TPSAssetsInfo {
	public let imageIdentifier: String? = nil
	public let imageURL: URL? = nil
}

public class LinkedDocument {
	public internal(set) var product: String?
}

public class SupportArticle {
	public internal(set) var identifier: String = ""
	public internal(set) var title: String?
	public internal(set) var body: String?
	public let supportSiteURLString: String? = nil
}

public class UserGuideTopic {
	public internal(set) var topicId: String?
}
