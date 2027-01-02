// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the assembly of TeaCharts, which a container of TeaFoundation loads.

import Foundation
import TeaCharts
import TeaFoundation

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

let assembly: Any = TeaCharts.FrameworkAssembly()
expect(assembly is BundleAssemblyType, "a bundle assembly")
if let loadable = assembly as? AssemblyType {
	_ = Container(assemblies: [loadable])
} else {
	expect(false, "an assembly")
}

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
