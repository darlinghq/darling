// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The state of the application and of its scenes. The managers only pass on what the application tells them: they
// observe nothing themselves. GUESS throughout. The monitors and the observer are class-bound, as on macOS 26.7.3.

import Foundation

public enum ScenePhase {
	case active
	case inactive
	case background
}

public struct SceneConnectionOptions {
	init() {}
}

// GUESS: the managers and the scene phase manager hold monitors and observers strongly, so one that never disposes
// its Disposable is never freed.

// GUESS: the three requirements are those whose method descriptors applications import.
public protocol ApplicationStateMonitor: AnyObject {
	func applicationDidFinishLaunching(withOptions: [ApplicationStateLaunchOptionKey: Any]?)
	func applicationDidEnterBackground()
	func applicationWillEnterForeground()
}

extension ApplicationStateMonitor {
	public func applicationDidFinishLaunching(withOptions: [ApplicationStateLaunchOptionKey: Any]?) {}
	public func applicationDidEnterBackground() {}
	public func applicationWillEnterForeground() {}
}

// GUESS: the requirements are those whose dispatch thunks applications import.
public protocol ApplicationStateManagerType {
	func applicationDidFinishLaunching(withOptions: [ApplicationStateLaunchOptionKey: Any]?)
	func didEnterBackground()
	func willEnterForeground()
	func add(monitor: ApplicationStateMonitor) -> Disposable
}

final class ApplicationStateManager: ApplicationStateManagerType {
	private let monitors = Listeners<ApplicationStateMonitor>()

	func applicationDidFinishLaunching(withOptions options: [ApplicationStateLaunchOptionKey: Any]?) {
		monitors.values.forEach { $0.applicationDidFinishLaunching(withOptions: options) }
	}

	func didEnterBackground() {
		monitors.values.forEach { $0.applicationDidEnterBackground() }
	}

	func willEnterForeground() {
		monitors.values.forEach { $0.applicationWillEnterForeground() }
	}

	// The monitor is kept until the disposable is disposed.
	func add(monitor: ApplicationStateMonitor) -> Disposable {
		monitors.add(monitor)
	}
}

// GUESS: the nine requirements are those whose method descriptors applications import.
public protocol SceneStateMonitor: AnyObject {
	func sceneWillConnectToSession(withOptions: SceneConnectionOptions)
	func sceneDidDisconnect()
	func sceneDidBecomeActive()
	func sceneDidBecomeActive(with: URL?, sourceApplication: String?, sceneID: String)
	func sceneWillResignActive()
	func sceneWillResignActive(with: String)
	func sceneDidEnterBackground()
	func sceneDidEnterBackground(with: String)
	func sceneWillEnterForeground()
}

extension SceneStateMonitor {
	public func sceneWillConnectToSession(withOptions: SceneConnectionOptions) {}
	public func sceneDidDisconnect() {}
	public func sceneDidBecomeActive() {}
	public func sceneDidBecomeActive(with: URL?, sourceApplication: String?, sceneID: String) {}
	public func sceneWillResignActive() {}
	public func sceneWillResignActive(with: String) {}
	public func sceneDidEnterBackground() {}
	public func sceneDidEnterBackground(with: String) {}
	public func sceneWillEnterForeground() {}
}

// GUESS: the requirements are those whose dispatch thunks applications import.
public protocol SceneStateManagerType {
	func sceneWillConnectToSession(withOptions: SceneConnectionOptions)
	func sceneDidDisconnect()
	func didBecomeActive()
	func didBecomeActive(with: URL?, sourceApplication: String?, sceneID: String)
	func willResignActive()
	func didEnterBackground()
	func willEnterForeground()
	func add(monitor: SceneStateMonitor) -> Disposable
}

final class SceneStateManager: SceneStateManagerType {
	private let monitors = Listeners<SceneStateMonitor>()
	/// Of the scene that last became active with an identifier.
	private var sceneID: String?

	private func tell(_ message: (SceneStateMonitor) -> ()) {
		monitors.values.forEach(message)
	}

	func sceneWillConnectToSession(withOptions options: SceneConnectionOptions) {
		tell { $0.sceneWillConnectToSession(withOptions: options) }
	}

	func sceneDidDisconnect() {
		tell { $0.sceneDidDisconnect() }
	}

	func didBecomeActive() {
		tell { $0.sceneDidBecomeActive() }
	}

	func didBecomeActive(with url: URL?, sourceApplication: String?, sceneID: String) {
		self.sceneID = sceneID
		tell { $0.sceneDidBecomeActive(with: url, sourceApplication: sourceApplication, sceneID: sceneID) }
	}

	func willResignActive() {
		tell { monitor in
			monitor.sceneWillResignActive()
			if let sceneID = sceneID {
				monitor.sceneWillResignActive(with: sceneID)
			}
		}
	}

	func didEnterBackground() {
		tell { monitor in
			monitor.sceneDidEnterBackground()
			if let sceneID = sceneID {
				monitor.sceneDidEnterBackground(with: sceneID)
			}
		}
	}

	func willEnterForeground() {
		tell { $0.sceneWillEnterForeground() }
	}

	func add(monitor: SceneStateMonitor) -> Disposable {
		monitors.add(monitor)
	}
}

// GUESS: the one requirement is the only method descriptor applications import.
public protocol ScenePhaseObserver: AnyObject {
	func scenePhaseChanged(old: ScenePhase, new: ScenePhase)
}

// GUESS: the requirements are those whose dispatch thunks applications import.
public protocol ScenePhaseManagerType {
	func addObserver(_ observer: ScenePhaseObserver) -> Disposable
	func onChange(old: ScenePhase, new: ScenePhase)
}

final class ScenePhaseManager: ScenePhaseManagerType {
	private let observers = Listeners<ScenePhaseObserver>()

	func addObserver(_ observer: ScenePhaseObserver) -> Disposable {
		observers.add(observer)
	}

	func onChange(old: ScenePhase, new: ScenePhase) {
		observers.values.forEach { $0.scenePhaseChanged(old: old, new: new) }
	}
}
