// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

// Not class-bound: on macOS 26 `any MacHelper` takes 40 bytes.
public protocol MacHelper {
	var soundEventPlayer: any SoundEventPlayerProtocol { get }
	func showContactPreviewPopover(sceneIdentifier: String, url: URL, rect: CGRect)
	func setPreventsApplicationTerminationWhenModal(sceneIdentifier: String)
	func openHelp(_ anchor: String, inBook book: String?)
}
