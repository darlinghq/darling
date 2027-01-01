// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Types that signatures of PodcastsUI name. The app imports the cases IntentDispatchTimeout.none and
// PageIntentInstrumentation.notInstrumented; anything else in them would be ours.

public enum IntentDispatchTimeout {
	case none
}

public enum PageIntentInstrumentation {
	case notInstrumented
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
