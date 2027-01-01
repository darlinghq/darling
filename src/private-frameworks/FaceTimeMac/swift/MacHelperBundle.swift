// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import FaceTimeMacHelperCore
import Foundation

final class SoundEventPlayer: NSObject, SoundEventPlayerProtocol {}

/// On macOS a bundle with AppKit code does this. Darling has no such bundle.
struct StubMacHelper: MacHelper {
	let soundEventPlayer: any SoundEventPlayerProtocol = SoundEventPlayer()
	func showContactPreviewPopover(sceneIdentifier: String, url: URL, rect: CGRect) { stub("MacHelper.showContactPreviewPopover") }
	func setPreventsApplicationTerminationWhenModal(sceneIdentifier: String) { stub("MacHelper.setPreventsApplicationTerminationWhenModal") }
	func openHelp(_ anchor: String, inBook book: String?) { stub("MacHelper.openHelp") }
}

public struct MacHelperBundle {
	public static let shared: any MacHelper = StubMacHelper()
}
