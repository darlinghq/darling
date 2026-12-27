// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

public protocol MacHelper: AnyObject {
	var soundEventPlayer: any SoundEventPlayerProtocol { get }
	func showContactPreviewPopover(sceneIdentifier: String, url: URL, rect: CGRect)
	func setPreventsApplicationTerminationWhenModal(sceneIdentifier: String)
	func openHelp(_ anchor: String, inBook book: String?)
}
