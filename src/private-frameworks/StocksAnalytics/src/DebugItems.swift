// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppAnalytics
import TeaUI

// GUESS: a row that shows the value under a title of our own.
extension String {
	public var denylistDescriptorValueDebugItem: DebugItem {
		DebugItem(title: "Denylist Descriptor", model: .label(self))
	}
}

extension DenylistDescriptor {
	// AppAnalytics keeps the value to itself, so the row shows the descriptor's description.
	public var debugItem: DebugItem {
		String(describing: self).denylistDescriptorValueDebugItem
	}
}
