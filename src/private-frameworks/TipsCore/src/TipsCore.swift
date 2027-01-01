// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Foundation
import os

private let subsystem = "org.darlinghq.TipsCore"

// A global constant is initialised once, so each of these is logged once.
private func noteGuess(_ text: StaticString) {
	os_log(text, log: OSLog(subsystem: subsystem, category: "guess"), type: .default)
}
private let actionGuess: Void = noteGuess("GUESS: URL.action parses no link and is unknown")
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

public func logDebug(_ log: TipsLog, _ message: String) {
	write(message, to: log, type: .debug)
}

extension URL {
	public enum TipSchemeAction: Hashable {
		case open(String?, String?, String?)
		case userGuide(String?, String?, String?, String?)
		case unknown
	}

	// GUESS: which links carry what is not known, so no link is recognised.
	public var action: TipSchemeAction {
		_ = actionGuess
		return .unknown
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

// Darling has no Tips content: these hold only what their caller gives them. A `final`
// or a `let` member has a direct getter, the others a dispatch thunk, as in the .tbd.
@objc(TPSAssetsInfo)
public class TPSAssetsInfo: NSObject {
	public final var videoIdentifier: String?
	public final var videoURL: URL?
	public final var imageIdentifier: String?
	public final var imageURL: URL?

	public override convenience init() {
		self.init(videoIdentifier: nil, videoURL: nil, imageIdentifier: nil, imageURL: nil)
	}

	public init(videoIdentifier: String?, videoURL: URL?, imageIdentifier: String?, imageURL: URL?) {
		self.videoIdentifier = videoIdentifier
		self.videoURL = videoURL
		self.imageIdentifier = imageIdentifier
		self.imageURL = imageURL
		super.init()
	}
}

@objc(TPSLinkedDocument)
public class LinkedDocument: NSObject {
	public var product: String?

	public override init() {
		super.init()
	}
}

public class SupportArticle {
	public private(set) var identifier: String
	public var title: String?
	public var body: String?
	public let supportSiteURLString: String? = nil

	public init(identifier: String) {
		self.identifier = identifier
	}
}

@objc(TPSUserGuideTopic)
public class UserGuideTopic: NSObject {
	public private(set) var productId: String
	public private(set) var version: String?
	public private(set) var topicId: String?

	public override init() {
		productId = ""
		version = nil
		super.init()
	}

	public init(productIdentifier: String, topicIdentifier: String?, version: String?) {
		productId = productIdentifier
		topicId = topicIdentifier
		self.version = version
		super.init()
	}
}
