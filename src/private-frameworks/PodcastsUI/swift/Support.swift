// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

private let stubLock = NSLock()
private var loggedStubs = Set<String>()

/// Says once per name that something does nothing here.
func logStub(_ name: String) {
	stubLock.lock()
	let isFirst = loggedStubs.insert(name).inserted
	stubLock.unlock()
	if isFirst {
		NSLog("PodcastsUI: %@ is a stub in Darling", name)
	}
}
