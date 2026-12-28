// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import TeaFoundation

private let logStub: Void = NSLog("TeaCharts: the assembly has nothing to register")

// Stub: no service of this framework is among the imported names.
public final class FrameworkAssembly: AssemblyType, BundleAssemblyType {
	public init() {}

	public func load(in container: ProxyContainer) {
		_ = logStub
	}
}
