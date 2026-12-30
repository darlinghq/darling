// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import UIKit

/// How the application was started. It reads the flags directly from the object, at offsets that this library exports.
public final class LaunchContext {
	public var launchedToTest = false
	public var launchedByUserActivity = false
	public static let shared = LaunchContext()
}

/// An URL that the application was asked to open, with what is known about the sender.
public struct OpenURL {
	let url: URL
	let isLaunchUrl: Bool
	let hasNoPromptEntitlement: Bool
	let hasCallLaunchEntitlement: Bool
	let isFromTrustedProcess: Bool
	// GUESS: fifth flag matching the 21-byte size measured on macOS 26.
	private let reservedFlag = false

	public init(url: URL, isLaunchUrl: Bool, hasNoPromptEntitlement: Bool, hasCallLaunchEntitlement: Bool, isFromTrustedProcess: Bool) {
		self.url = url
		self.isLaunchUrl = isLaunchUrl
		self.hasNoPromptEntitlement = hasNoPromptEntitlement
		self.hasCallLaunchEntitlement = hasCallLaunchEntitlement
		self.isFromTrustedProcess = isFromTrustedProcess
	}

	/// The sender's entitlements are not known here, so it counts as untrusted.
	public init?(context: UIOpenURLContext, isLaunchUrl: Bool) {
		self.init(url: context.url, isLaunchUrl: isLaunchUrl, hasNoPromptEntitlement: false, hasCallLaunchEntitlement: false,
			isFromTrustedProcess: false)
	}
}

extension NSNotification.Name {
	public static let recentsBecameVisible = NSNotification.Name("recentsBecameVisible")
}

public final class Defaults {
	public static let shared = Defaults()

	// GUESS: the name of the setting.
	public var isAlwaysOnTop: Bool {
		get { UserDefaults.standard.bool(forKey: "alwaysOnTop") }
		set { UserDefaults.standard.set(newValue, forKey: "alwaysOnTop") }
	}
}

extension URL {
	private func hasScheme(_ name: String) -> Bool { scheme?.lowercased() == name }

	public var isTelephonyURL: Bool { hasScheme("tel") }
	public var isPhoneAppVoicemailURL: Bool { hasScheme("vmshow") }
	/// The message that a voicemail URL is about, such as vmshow://message?uuid=...
	public var voicemailMessageUUID: UUID? {
		guard isPhoneAppVoicemailURL else { return nil }
		return URLComponents(url: self, resolvingAgainstBaseURL: true)?.queryItems?.first { $0.name == "uuid" }?.value.flatMap(UUID.init)
	}
	/// GUESS: always no. macOS answered no for every URL that was tried, so the form of such a URL is not known.
	public var isFaceTimeAppViewLinkDetailsURL: Bool { false }
}

/// Tells whether the application was started by an URL or activity that it receives later.
public final class LaunchByUrlMonitor {
	// GUESS: 24 bytes of POD padding so instanceSize is 40 as measured on macOS 26 for non-resilient allocation.
	private var storage: (UInt64, UInt64, UInt64) = (0, 0, 0)

	public init() {}
	// GUESS: always no, as a new monitor answers on macOS. What makes it say yes is not known.
	public func isReceivedWithLaunchPayload(url: URL) -> Bool { false }
	public func isReceivedWithLaunchPayload(userActivity: NSUserActivity) -> Bool { false }
}
