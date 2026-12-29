// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import TeaFoundation
import TeaSettings

// GUESS: which services the original registers is not known, so none is registered.
public struct CookingAssembly: AssemblyType {
	public init() {}

	public func load(in container: ProxyContainer) { _ = loadLogged }
}

// The line of the Objective-C stub classes, once.
private let loadLogged: Void = NSLog("%@", "Stub called: load(in:) in \(String(reflecting: CookingAssembly.self))")

// GUESS: Assembly conforms to BundleAssemblyType with no known registered services.
public final class Assembly: BundleAssemblyType {
	public init() {}
}

// GUESS: protocol requirements and class-bound constraints are not among the imported names.
public protocol NowPlayingPresenting {}

public protocol HeadlineProviderFactoryType {}

extension Settings {
	public struct NewsArticlesModules {
		public struct EndOfArticleFeed {
			public final class ConfigOverrides {
				// GUESS: setting key and empty default value.
				public static let url = Setting<String>(
					"newsarticles.endOfArticleFeed.configOverrides.url",
					defaultValue: "",
					domain: .standard,
					access: .public
				)

				public init() {}
			}

			public static let configOverrides = ConfigOverrides()
		}
	}
}
