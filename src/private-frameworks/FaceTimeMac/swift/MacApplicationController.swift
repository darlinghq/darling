// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import ConversationKit
import ConversationKitShims
import FaceTimeAuthentication
import FaceTimeMacHelperCore
import FaceTimeMacShims
import FaceTimeSettingsUI
import Foundation
import UIKit

public protocol AppRuntime {}
public protocol SceneControllerProtocol {}
public protocol NotificationServiceManagerProtocol {}

struct NotificationServiceManager: NotificationServiceManagerProtocol {}

/// The part of the application that is the same for FaceTime and Phone: its window, menus and alerts.
public final class MacApplicationController {
	public struct RootViewControllerPresentation {
		let create: () -> UIViewController & PowerSaverObserver
		let onPresent: (UIViewController) -> ()
		let onDestroy: () -> ()

		public init(create: @escaping () -> UIViewController & PowerSaverObserver, onPresent: @escaping (UIViewController) -> (),
			onDestroy: @escaping () -> ()) {
			self.create = create
			self.onPresent = onPresent
			self.onDestroy = onDestroy
		}
	}

	private static var instance: MacApplicationController?

	public static var shared: MacApplicationController {
		guard let instance else { fatalError("FaceTimeMac: MacApplicationController.initializeInstance was not called") }
		return instance
	}

	public let notificationServiceManager: any NotificationServiceManagerProtocol = NotificationServiceManager()
	let presentation: RootViewControllerPresentation
	let appRuntime: any AppRuntime
	let daemonConnectionController: any DaemonConnectionControlling
	let appKitHelper: any MacHelper
	let dockMenuBuilder: () -> ()
	let touchBar: (() -> (any DFRControllerProtocol)?)?

	init(presentation: RootViewControllerPresentation, appRuntime: any AppRuntime, daemonConnectionController: any DaemonConnectionControlling,
		appKitHelper: any MacHelper, dockMenuBuilder: @escaping () -> (), touchBar: (() -> (any DFRControllerProtocol)?)?) {
		self.presentation = presentation
		self.appRuntime = appRuntime
		self.daemonConnectionController = daemonConnectionController
		self.appKitHelper = appKitHelper
		self.dockMenuBuilder = dockMenuBuilder
		self.touchBar = touchBar
	}

	public static func initializeInstance(rootViewControllerPresentation: RootViewControllerPresentation, appRuntime: any AppRuntime,
		daemonConnectionController: any DaemonConnectionControlling, appKitHelper: any MacHelper, dockMenuBuilder: @escaping () -> (),
		touchBar: (() -> (any DFRControllerProtocol)?)?) {
		instance = MacApplicationController(presentation: rootViewControllerPresentation, appRuntime: appRuntime,
			daemonConnectionController: daemonConnectionController, appKitHelper: appKitHelper, dockMenuBuilder: dockMenuBuilder, touchBar: touchBar)
	}

	public func makeAndConfigureWindow(for scene: UIWindowScene, willConnectTo session: UISceneSession,
		options: UISceneConnectionOptions) throws -> UIWindow {
		let window = UIWindow(windowScene: scene)
		let controller = presentation.create()
		window.rootViewController = controller
		window.makeKeyAndVisible()
		presentation.onPresent(controller)
		return window
	}

	public func updatePresentation() { stub("MacApplicationController.updatePresentation") }

	public var muteMenuState = UIMenuElement.State.off
	public var alwaysOnTopMenuState: UIMenuElement.State { Defaults.shared.isAlwaysOnTop ? .on : .off }
	public var togglePortraitLandscapeTitle: String { "Rotate Video" }

	public func openSettings(initialTab: SettingsToolBarItem) async { stub("MacApplicationController.openSettings") }
	public func open(url: OpenURL, launchToOpenUrl: Bool) async { stub("MacApplicationController.open") }
	public func presentAlert(_ configuration: AlertConfiguration, standalone: Bool) { stub("MacApplicationController.presentAlert") }
	public func presentUnknownContactPopover(handle: String, isEmail: Bool, customSourceView: UIView?, sourceRect: CGRect) async {
		stub("MacApplicationController.presentUnknownContactPopover")
	}

	// Nothing says that this call ends the process, so it does not.
	public func terminateApp() { stub("MacApplicationController.terminateApp") }
}

public func handleContinuationOfUserActivity(userActivity: NSUserActivity, callCenter: TUCallCenter,
	sceneController: any SceneControllerProtocol, presentAlert: @escaping (AlertConfiguration) -> ()) {
	stub("handleContinuationOfUserActivity")
}
