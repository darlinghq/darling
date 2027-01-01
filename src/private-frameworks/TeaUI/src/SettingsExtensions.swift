// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// TeaSettings extensions exported by TeaUI. GUESS: setting keys, defaults, and TestSuite cases.

import Foundation
import TeaSettings

extension Settings {
	public struct Blueprint {
		public struct Impressions {
			// GUESS: default scroll delta threshold in points.
			public static let scrollDelta = Setting<Double>(
				"teaui.blueprint.impressions.scrollDelta",
				defaultValue: 0.0,
				domain: .standard,
				access: .public
			)
		}
	}

	public struct Container {
		// GUESS: raw string cases for container test suite selection.
		public enum TestSuite: String, Settable {
			case none
			case automation
			case performance
		}

		public static let testSuite = Setting<TestSuite>(
			"teaui.container.testSuite",
			defaultValue: .none,
			domain: .standard,
			access: .public
		)
	}
}
