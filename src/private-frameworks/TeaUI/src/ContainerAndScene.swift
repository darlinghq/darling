// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Container management, scene lifecycle, bootstrapping, and background tasks. GUESS throughout.

import CoreGraphics
import Dispatch
import Foundation
import TeaFoundation
import UIKit

public enum ContainerScope {
	case application
	case scene
}

public final class ContainerEnviromentProvider {
	public init() {}

	// GUESS: checks launch arguments for automation/performance suites, defaulting to .normal.
	public func enviroment(for application: UIApplication, processInfo: ProcessInfo) -> Container.Environment {
		let args = (processInfo.arguments() as? [String]) ?? []
		if args.contains("-TeaAutomation") || args.contains("--automation") {
			return .testing(`_`: .automation)
		}
		if args.contains("-TeaPerformance") || args.contains("--performance") {
			return .testing(`_`: .performance)
		}
		return .normal
	}
}

public final class ContainerManager {
	private let lock = NSLock()
	private let singletonPool: SingletonPool
	private let assemblies: [AssemblyType]
	public let containerEnvironment: Container.Environment
	private var applicationContainer: Container?

	public init(
		singletonPool: SingletonPool,
		bundleAssemblies: [BundleAssemblyType],
		assemblies: [AssemblyType]
	) {
		self.singletonPool = singletonPool
		let fromBundles = bundleAssemblies.compactMap { $0 as? AssemblyType }
		self.assemblies = fromBundles + assemblies
		self.containerEnvironment = ContainerEnviromentProvider().enviroment(
			for: UIApplication.shared,
			processInfo: ProcessInfo.processInfo
		)
	}

	// GUESS: application scope reuses one container; scene scope creates a fresh container sharing singletonPool.
	public func container(for scope: ContainerScope) -> Container {
		switch scope {
		case .application:
			lock.lock()
			if let existing = applicationContainer {
				lock.unlock()
				return existing
			}
			lock.unlock()
			// Construct outside lock: assembly load(in:) acquires singletonPool.lock and may re-enter.
			let created = Container(assemblies: assemblies, environment: containerEnvironment, pool: singletonPool)
			lock.lock()
			defer { lock.unlock() }
			if let existing = applicationContainer {
				return existing
			}
			applicationContainer = created
			return created
		case .scene:
			return Container(assemblies: assemblies, environment: containerEnvironment, pool: singletonPool)
		}
	}
}

public final class FrameworkAssembly: BundleAssemblyType {
	public init() {}
}

public protocol SceneProviderType {
	func register(_ windowScene: UIWindowScene)
}

public final class SceneProvider: SceneProviderType {
	private let lock = NSLock()
	private weak var scene: UIWindowScene?

	public init() {}

	public func register(_ windowScene: UIWindowScene) {
		lock.lock()
		scene = windowScene
		lock.unlock()
	}
}

open class WindowScene: UIWindowScene {}

open class SceneDelegate: UIResponder, UIWindowSceneDelegate {
	public var window: UIWindow?
}

// GUESS: no case is imported; placeholder enum for AppMonitor.trigger(event:).
public enum AppMonitorEvent {
	case didFinishLaunching
}

public final class AppMonitor {
	private let lock = NSLock()
	private var events: [AppMonitorEvent] = []

	public init() {}

	// GUESS: records triggered events without side effects.
	public func trigger(event: AppMonitorEvent) {
		lock.lock()
		events.append(event)
		lock.unlock()
	}
}

public final class Bootstrapper {
	private let lock = NSLock()
	private var bootstrapped = false
	private var pending: [(DispatchQueue, () -> Void)] = []

	public init() {}

	// GUESS: marks bootstrapped, updates window size if given, and drains queued afterBootstrap blocks.
	public func startBootstrapping(
		window: UIWindow,
		shouldOnboard: Bool,
		shouldCollapseSidebar: Bool,
		defaultWindowSize: CGSize?
	) {
		if let size = defaultWindowSize, size.width > 0, size.height > 0 {
			window.frame = CGRect(origin: window.frame.origin, size: size)
		}
		lock.lock()
		bootstrapped = true
		let callbacks = pending
		pending.removeAll()
		lock.unlock()
		for (queue, block) in callbacks {
			queue.async(execute: block)
		}
	}

	public func startBootstrapping(
		window: UIWindow,
		shouldOnboard: Bool,
		shouldCollapseSidebar: Bool
	) {
		startBootstrapping(
			window: window,
			shouldOnboard: shouldOnboard,
			shouldCollapseSidebar: shouldCollapseSidebar,
			defaultWindowSize: nil
		)
	}

	public func afterBootstrap(on queue: DispatchQueue, run block: @escaping () -> Void) {
		lock.lock()
		if bootstrapped {
			lock.unlock()
			queue.async(execute: block)
		} else {
			pending.append((queue, block))
			lock.unlock()
		}
	}
}

public final class AppBackgroundTaskManager: BackgroundTaskManagerType {
	public init() {}
}

public protocol StateRestorationActivityProvider: AnyObject {
	var stateRestorationActivity: NSUserActivity? { get set }
}

public final class StateRestoreController {
	private let timeWindow: Double
	private let isStateRestorationEnabled: Bool
	private let shouldAlwaysAllowStateRestoration: Bool

	public init(
		timeWindow: Double,
		isStateRestorationEnabled: Bool,
		shouldAlwaysAllowStateRestoration: Bool
	) {
		self.timeWindow = timeWindow
		self.isStateRestorationEnabled = isStateRestorationEnabled
		self.shouldAlwaysAllowStateRestoration = shouldAlwaysAllowStateRestoration
	}
}
