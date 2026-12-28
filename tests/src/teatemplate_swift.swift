// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for TeaTemplate.framework. The framework has no public documentation, so this checks what
// Darling decided.
import Foundation
import TeaTemplate

#if !DARLING
#error("build with -D DARLING")
#endif

var failures = 0
func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

expect(!Logging.debuggingEnabled, "logging starts off")
Logging.debuggingEnabled = true
expect(Logging.debuggingEnabled, "logging keeps on")
Logging.debuggingEnabled = false
expect(!Logging.debuggingEnabled, "logging keeps off")

if failures == 0 { print("PASS") }
exit(failures == 0 ? 0 : 1)
