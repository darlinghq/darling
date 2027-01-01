// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import TeaFoundation
import TeaSettings

// GUESS: Assembly conforms to BundleAssemblyType with no known registered services.
public final class Assembly: BundleAssemblyType {
	public init() {}
}

extension Settings {
	public struct Engagement {
		public struct Presentation {
			// GUESS: setting key and default value.
			public static let disableAllPresentations = Setting<Bool>(
				"newsengagement.engagement.presentation.disableAllPresentations",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
		}
	}
}
