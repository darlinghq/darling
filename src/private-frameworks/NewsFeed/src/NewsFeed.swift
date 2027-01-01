// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import CoreGraphics
import Dispatch
import Foundation
import QuartzCore
import TeaFoundation
import TeaSettings
import UIKit

// GUESS: which services the original registers is not known, so none is registered.
public final class CookingAssembly: AssemblyType {
	public init() {}

	public func load(in container: ProxyContainer) { _ = loadLogged }
}

// The line of the Objective-C stub classes, once.
private let loadLogged: Void = NSLog("%@", "Stub called: load(in:) in \(String(reflecting: CookingAssembly.self))")

// GUESS: Assembly conforms to BundleAssemblyType with no known registered services.
public final class Assembly: BundleAssemblyType {
	public init() {}
}

// GUESS: what it holds is not known.
public struct BundleSession {}

// GUESS: no requirement of these protocols is among the imported names, and they are not class-bound.
public protocol BundleSessionManagerType {}

public protocol BundleSubscriptionDetectionManagerType {}

public protocol SportsLiveActivityManagerType {}

public protocol HeadlineServiceType {}

public protocol ShareLinkProviderType {}

public protocol ArticleOptionsProviderType {}

public protocol OpenArticleIntentNavigatorType {}

// GUESS: FeedItemDismissalStorageType only imports clear() and is not class-bound.
public protocol FeedItemDismissalStorageType {
	func clear()
}

// GUESS: final, discards sceneStateManager, and has no known methods or state.
public final class SportsLiveActivityManager: SportsLiveActivityManagerType {
	public init(sceneStateManager: SceneStateManagerType) {}
}

// GUESS: empty conforming value type for SavedArticleOptionsProvider.
public struct SavedArticleOptionsProvider: ArticleOptionsProviderType {
	public init() {}
}

// GUESS: empty class for AppActivationURLHandler with default initializer.
public final class AppActivationURLHandler {
	public init() {}
}

// GUESS: raw string cases for FeedAutoRefreshStrategy.
public enum FeedAutoRefreshStrategy: String, Settable, Sendable {
	case never
	case onAppear
	case periodic
}

// GUESS: OpenArticleIntent provides minimal AppIntent conformance with Darling's own title.
public struct OpenArticleIntent: AppIntent {
	public static var title: LocalizedStringResource { "Open Article" }

	public init() {}

	public func perform() async throws -> some IntentResult {
		.result()
	}
}

extension Double {
	// GUESS from the name: elapsed milliseconds between self (a CACurrentMediaTime timestamp) and now.
	public func millisecondsUntilCurrentMediaTime() -> Double {
		(CACurrentMediaTime() - self) * 1000.0
	}
}

extension DispatchQueue {
	public static func global(qualityOfService: NSQualityOfService) -> DispatchQueue {
		let qos: DispatchQoS.QoSClass
		switch qualityOfService {
		case .userInteractive:
			qos = .userInteractive
		case .userInitiated:
			qos = .userInitiated
		case .utility:
			qos = .utility
		case .background:
			qos = .background
		case .default:
			qos = .default
		@unknown default:
			qos = .default
		}
		return DispatchQueue.global(qos: qos)
	}
}

extension UIColor {
	// GUESS: parses #RGB, #RGBA, #RRGGBB, and #RRGGBBAA hex strings (with optional leading '#');
	// malformed strings fall back to opaque black.
	public convenience init(hex: String) {
		var trimmed = hex.trimmingCharacters(in: .whitespacesAndNewlines)
		if trimmed.hasPrefix("#") {
			trimmed.removeFirst()
		}
		var r: CGFloat = 0
		var g: CGFloat = 0
		var b: CGFloat = 0
		var a: CGFloat = 1
		if trimmed.allSatisfy({ $0.isASCII && $0.isHexDigit }), let value = UInt64(trimmed, radix: 16) {
			switch trimmed.count {
			case 3:
				r = CGFloat(((value >> 8) & 0xF) * 17) / 255.0
				g = CGFloat(((value >> 4) & 0xF) * 17) / 255.0
				b = CGFloat((value & 0xF) * 17) / 255.0
			case 4:
				r = CGFloat(((value >> 12) & 0xF) * 17) / 255.0
				g = CGFloat(((value >> 8) & 0xF) * 17) / 255.0
				b = CGFloat(((value >> 4) & 0xF) * 17) / 255.0
				a = CGFloat((value & 0xF) * 17) / 255.0
			case 6:
				r = CGFloat((value >> 16) & 0xFF) / 255.0
				g = CGFloat((value >> 8) & 0xFF) / 255.0
				b = CGFloat(value & 0xFF) / 255.0
			case 8:
				r = CGFloat((value >> 24) & 0xFF) / 255.0
				g = CGFloat((value >> 16) & 0xFF) / 255.0
				b = CGFloat((value >> 8) & 0xFF) / 255.0
				a = CGFloat(value & 0xFF) / 255.0
			default:
				break
			}
		}
		self.init(red: r, green: g, blue: b, alpha: a)
	}
}

extension Settings {
	// GUESS: setting keys and defaults inferred from symbol names.
	public struct NewsFeedModule {
		public struct Debug {
			public struct Format {
				public static let host = Setting<String>(
					"newsfeed.debug.format.host",
					defaultValue: "",
					domain: .standard,
					access: .public
				)
				public static let port = Setting<String>(
					"newsfeed.debug.format.port",
					defaultValue: "",
					domain: .standard,
					access: .public
				)
			}
		}

		public struct Format {
			public static let ignorePackageCache = Setting<Bool>(
				"newsfeed.format.ignorePackageCache",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let prefetchWebArchives = Setting<Bool>(
				"newsfeed.format.prefetchWebArchives",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let prefetchDataResources = Setting<Bool>(
				"newsfeed.format.prefetchDataResources",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let loadPackagesFromDebugServerDropbox = Setting<Bool>(
				"newsfeed.format.loadPackagesFromDebugServerDropbox",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
		}

		public struct Layout {
			public static let enableLogDebugging = Setting<Bool>(
				"newsfeed.layout.enableLogDebugging",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let enableVisualDebugging = Setting<Bool>(
				"newsfeed.layout.enableVisualDebugging",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
		}
	}
}
