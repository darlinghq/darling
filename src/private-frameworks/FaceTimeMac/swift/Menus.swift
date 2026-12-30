// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import ConversationKitShims
import FaceTimeMacShims
import Foundation
import UIKit

func stub(_ name: String) {
	NSLog("STUB: FaceTimeMac.%@ does nothing", name)
}

// GUESS: the cases, their order and the value of each. The module is not resilient, so the application passes a number.
public enum AppMode {
	case faceTime, phone
}

public final class VideoMenuHandler {
	public func toggleFollowSystemCamera(_ command: UICommand) { stub("VideoMenuHandler.toggleFollowSystemCamera") }
}

public final class MenuBar: NSObject {
	public let videoMenuHandler = VideoMenuHandler()
	let appMode: AppMode
	let action: () -> ()

	public init(appMode: AppMode, _ action: @escaping () -> ()) {
		self.appMode = appMode
		self.action = action
		super.init()
	}

	/// UIKit's own menus stay as they are.
	public func buildMenuBarMenus(_ builder: any UIMenuBuilder) { stub("MenuBar.buildMenuBarMenus") }
}

// GUESS: no requirement is known, here and below.
public protocol RecentsController {}

public final class DockMenuBuilder {
	public static let shared = DockMenuBuilder()
	private let lock = NSLock()
	private var cachedRecentsController: FTRecentsController?
	/// Returns a cached stub FTRecentsController (defined in src/FTRecentsController.m).
	public var recentsController: FTRecentsController {
		lock.lock()
		defer { lock.unlock() }
		if let cached = cachedRecentsController { return cached }
		let controller = FTRecentsController()
		cachedRecentsController = controller
		return controller
	}
	public func buildMenu() { stub("DockMenuBuilder.buildMenu") }
	public func makeRecentCall(callIdentifier: String) { stub("DockMenuBuilder.makeRecentCall") }
}

public final class MacDockMenuItemsProvider {
	// GUESS: both texts.
	public static let dockMenuItemType = "dockMenuItemType"
	public static let callIdentifierKey = "callIdentifier"
}

/// Macs with a Touch Bar only; Darling has none.
public func makeFaceTimeTouchBar(delegate: any DFRControllerDelegate, callFilter: TUCallHistoryControllerOptions,
	recentsItemsProvider: ((CHRecentCall) -> FTRecentsItem)?) -> (any DFRControllerProtocol)? {
	nil
}
