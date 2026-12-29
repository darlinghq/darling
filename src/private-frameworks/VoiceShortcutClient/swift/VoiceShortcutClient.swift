// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import os
import VoiceShortcutClientShim

public enum ShortcutsFeatureFlags: Hashable, Sendable {
	case macAutomations
	case macShowShareForNewBlankAutomations

	public var isFeatureEnabled: Bool {
		// GUESS: domain "Shortcuts" and case name as feature key for libsystem_featureflags.
		switch self {
		case .macAutomations:
			return _os_feature_enabled_impl("Shortcuts", "macAutomations")
		case .macShowShareForNewBlankAutomations:
			return _os_feature_enabled_impl("Shortcuts", "macShowShareForNewBlankAutomations")
		}
	}
}

public struct WFLog {
	public static subscript(_ category: WFLogCategoryName) -> Logger {
		Logger(
			subsystem: String(cString: WFLogSubsystem),
			category: String(cString: category.rawValue)
		)
	}
}
