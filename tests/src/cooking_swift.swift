// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the assemblies of CookingKit and CookingSupport. It shows that the program compiles and links
// against them, that the assemblies can be made and the container loads one, and that it still resolves the test's
// own service. It cannot show what they register: the resolver does not list its services.

import CookingKit
import CookingSupport
import Foundation
import TeaFoundation

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

final class Pantry {}

struct OwnAssembly: AssemblyType {
	func load(in container: ProxyContainer) {
		container.public.register(Pantry.self, name: nil) { _ in Pantry() }
	}
}

let _: [any BundleAssemblyType] = [CookingKit.Assembly(), CookingSupport.Assembly()]
let news: any AssemblyType = NewsIntegrationAssembly()
let container = Container(assemblies: [news, OwnAssembly()])
expect(container.resolver.resolve(Pantry.self) != nil, "the container still resolves what the test registered")

if failures == 0 {
	print("PASS cooking")
}
exit(failures == 0 ? 0 : 1)
