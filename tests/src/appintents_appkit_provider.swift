// Copyright (C) 2026 Darling Developers
//
// AppIntents with AppKit: NSView keeps the closure that describes the entities it shows. It makes views but no window,
// and never calls the closure: only the system can make its argument.
//
// Builds for Darling only, with -Xfrontend -enable-cross-import-overlays: the macOS SDK does not declare the property.
import AppIntents
import AppKit
import Foundation

final class Token {}
var failures = 0
func check(_ ok: Bool, _ what: String) { print("\(ok ? "PASS" : "FAIL"): \(what)"); if !ok { failures += 1 } }

@MainActor func run() {
	let symbol = "$sSo6NSViewC012_AppIntents_B3KitE26appEntityUIElementProviderSay0bC00bfG0VGAB_AE0bF17UIElementsContextVtcSgvs"
	check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), symbol) != nil, "the setter is exported under its name")
	let first = NSView(frame: .zero), second = NSView(frame: .zero)
	check(first.appEntityUIElementProvider == nil, "a new view has none")
	weak var captured: Token?
	autoreleasepool {
		let token = Token()
		captured = token
		first.appEntityUIElementProvider = { _, _ in _ = token; return [] }
	}
	check(first.appEntityUIElementProvider != nil, "it is kept")
	check(captured != nil, "the view holds the closure")
	check(second.appEntityUIElementProvider == nil, "another view has none")
	autoreleasepool { first.appEntityUIElementProvider = nil }
	check(first.appEntityUIElementProvider == nil, "it is cleared")
	check(captured == nil, "a cleared closure is released")
}

MainActor.assumeIsolated { run() }
exit(failures == 0 ? 0 : 1)
