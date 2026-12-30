// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import AppleMediaServicesKitInternal
import Darwin
import SnippetUI

private var failures = 0

private func check(_ cond: Bool, _ msg: String) {
	if !cond {
		fputs("FAIL: \(msg)\n", stderr)
		failures += 1
	}
}

private struct DummyCoreError: AMSCoreErrorProtocol, Equatable {
	let code: Int
}

private func checkSymbols() {
	let snippetPath = "/System/Library/PrivateFrameworks/SnippetUI.framework/Versions/A/SnippetUI"
	if let handle = dlopen(snippetPath, RTLD_NOW) {
		defer { dlclose(handle) }
		let sym = "$sSo7NSImageC9SnippetUIE10systemName24accessibilityDescriptionABSgSS_SSSgtcfC"
		check(dlsym(handle, sym) != nil, "missing SnippetUI symbol \(sym)")
	} else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen SnippetUI failed: \(err)")
	}

	let amsPath = "/System/Library/PrivateFrameworks/AppleMediaServicesKitInternal.framework/Versions/A/AppleMediaServicesKitInternal"
	if let handle = dlopen(amsPath, RTLD_NOW) {
		defer { dlclose(handle) }
		for sym in [
			"$s29AppleMediaServicesKitInternal13MescalServiceV5ErrorO07amsCoreH0yAeA07AMSCoreH8Protocol_pcAEmFWC",
			"$s29AppleMediaServicesKitInternal13MescalServiceV5ErrorOMa",
		] {
			check(dlsym(handle, sym) != nil, "missing AppleMediaServicesKitInternal symbol \(sym)")
		}
	} else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen AppleMediaServicesKitInternal failed: \(err)")
	}
}

private func checkSnippetUI() {
	if let img = NSImage(systemName: "star", accessibilityDescription: "favorite") {
		check(img.accessibilityDescription == "favorite", "NSImage(systemName:) forwards accessibilityDescription")
	} else {
		check(false, "NSImage(systemName: \"star\") unexpectedly returned nil")
	}

	if let imgNoDesc = NSImage(systemName: "star", accessibilityDescription: nil) {
		check(imgNoDesc.accessibilityDescription == nil, "NSImage(systemName:) preserves nil accessibilityDescription")
	} else {
		check(false, "NSImage(systemName: \"star\", accessibilityDescription: nil) unexpectedly returned nil")
	}

	let empty = NSImage(systemName: "", accessibilityDescription: "empty")
	check(empty == nil, "NSImage(systemName: \"\") returns nil")

	let unknown = NSImage(systemName: "darling.nonexistent.symbol.name", accessibilityDescription: nil)
	check(unknown == nil, "NSImage(systemName:) returns nil for unknown symbol")
}

private func checkAMSKitInternal() {
	let inner = DummyCoreError(code: 42)
	let wrapped: Error = MescalService.Error.amsCoreError(inner)
	if case MescalService.Error.amsCoreError(let payload) = wrapped {
		check((payload as? DummyCoreError) == inner, "MescalService.Error.amsCoreError preserves payload")
	} else {
		check(false, "MescalService.Error.amsCoreError failed pattern match")
	}
}

checkSymbols()
checkSnippetUI()
checkAMSKitInternal()

if failures != 0 {
	fputs("FAIL snippetui_amskit_swift: \(failures) failure(s)\n", stderr)
	exit(1)
}
print("PASS snippetui_amskit_swift")
