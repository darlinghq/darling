// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

// Only the case that applications import; the others are not known.
public enum AlertIdentifier {
	case call(String)
}

public class AlertConfiguration: NSObject {
	let showDummyUIKitView: Bool
	let isAudio: Bool
	let ignoresDND: Bool

	public init(showDummyUIKitView: Bool, isAudio: Bool, ignoresDND: Bool) {
		self.showDummyUIKitView = showDummyUIKitView
		self.isAudio = isAudio
		self.ignoresDND = ignoresDND
		super.init()
	}
}
