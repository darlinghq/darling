// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit

public extension NSImage {
	convenience init?(systemName: String, accessibilityDescription: String?) {
		self.init(systemSymbolName: systemName, accessibilityDescription: accessibilityDescription)
	}
}
