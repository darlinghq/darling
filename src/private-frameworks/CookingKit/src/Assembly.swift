// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import TeaFoundation

// GUESS: which services the original registers is not known, so none is registered.
public struct Assembly: BundleAssemblyType {
	public init() {}
}

// GUESS: which services the original registers is not known, so none is registered.
public struct NewsIntegrationAssembly: AssemblyType {
	public init() {}

	public func load(in container: ProxyContainer) { _ = loadLogged }
}

// The line of the Objective-C stub classes, once.
private let loadLogged: Void = NSLog("%@", "Stub called: load(in:) in \(String(reflecting: NewsIntegrationAssembly.self))")
