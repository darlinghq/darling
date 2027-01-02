// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

private let formatGuessLog: Void = NSLog("ContinuityLaunchRequest(decoding:): the format is a guess")
private let translationStubLog: Void = NSLog("Stub called: ContinuityLaunchRequest.translateIfNeeded, the request is not translated")

public struct ContinuityLaunchRequest: Sendable {
	public let type: String

	// GUESS: the four texts.
	public static var appLaunchType: String { "app" }
	public static var widgetLaunchType: String { "widget" }
	public static var notificationLaunchType: String { "notification" }
	public static var liveActivityLaunchType: String { "liveActivity" }

	// GUESS: a request is encoded as a JSON object with the key "type".
	public init(decoding data: Data) throws {
		_ = formatGuessLog
		type = try JSONDecoder().decode(Wire.self, from: data).type
	}

	private struct Wire: Decodable {
		let type: String
	}

	// Stub: what is translated is not known.
	public func translateIfNeeded() -> ContinuityLaunchRequest {
		_ = translationStubLog
		return self
	}
}
