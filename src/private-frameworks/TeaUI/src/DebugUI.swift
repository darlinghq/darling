// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Debug bundle, window, navigation controller, and settings item types. GUESS where noted.

import Foundation
import TeaSettings
import UIKit

public struct DebugBundle {
	private let bundle: Bundle

	public init(bundle: Bundle) {
		self.bundle = bundle
	}

	// GUESS: reads CFBundleDisplayName / CFBundleName, falling back to bundleIdentifier.
	public var name: String {
		(bundle.object(forInfoDictionaryKey: "CFBundleDisplayName") as? String)
			?? (bundle.object(forInfoDictionaryKey: "CFBundleName") as? String)
			?? bundle.bundleIdentifier
			?? ""
	}

	// GUESS: formats short version and build number from Info.plist.
	public var displayVersion: String {
		let short = bundle.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String
		let build = bundle.object(forInfoDictionaryKey: "CFBundleVersion") as? String
		switch (short, build) {
		case let (s?, b?) where !b.isEmpty && b != s:
			return "\(s) (\(b))"
		case let (s?, _):
			return s
		case let (_, b?):
			return b
		default:
			return ""
		}
	}
}

public protocol DebugWindowDelegate: AnyObject {
	func debugViewController(for window: DebugWindow) -> UIViewController
}

open class DebugWindow: UIWindow {
	// GUESS: stored weakly so the delegate does not create a retain cycle with the window.
	public final weak var debugDelegate: DebugWindowDelegate?
}

open class DebugNavigationController: UINavigationController {}

public struct DebugItem: Groupable {
	public let label: String
	private let model: DebugModel

	public init(title: String, model: DebugModel) {
		self.label = title
		self.model = model
	}

	// GUESS: Groupable conformance backed by standard cell style (or button for .action).
	public var cellStyle: SettingCellStyle {
		if case .action(let run) = model {
			return .button(.default, [], run)
		}
		return .standard
	}

	public var isEnabled: Bool { true }
}
