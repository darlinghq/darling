// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Types that signatures of PodcastsUI name. No imported name shows a case or a member of them: those are ours.

public enum IntentDispatchTimeout {
	case none
}

public enum PageIntentInstrumentation {
	case none
}

extension PageMetrics {
	/// What one event of a page would carry.
	public struct Instruction {
		public let fields: [String: Any]

		public init(fields: [String: Any]) {
			self.fields = fields
		}
	}
}
