// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Startup tasks. GUESS throughout: the names are those that applications import.

import Foundation

// No key is among the imported names, so the dictionaries of launch options are empty.
public enum ApplicationStateLaunchOptionKey: Hashable {}

public enum StartupTaskExecutionPhase {
	case willFinishLaunching
	case didFinishLaunching
	case afterLaunching
}

public struct StartupTaskGroup {
	init() {}
}

// GUESS: the four requirements are those whose method descriptors applications import.
public protocol StartupTaskType {
	var executionPhase: StartupTaskExecutionPhase { get }
	var group: StartupTaskGroup { get }
	func run(launchOptions: [ApplicationStateLaunchOptionKey: Any]) -> Promise<()>
	func run() -> Promise<()>
}

extension StartupTaskType {
	public var group: StartupTaskGroup { StartupTaskGroup() }

	// GUESS: a task that does not care about the options implements this one.
	public func run(launchOptions: [ApplicationStateLaunchOptionKey: Any]) -> Promise<()> {
		run()
	}

	public func run() -> Promise<()> {
		Promise(value: ())
	}
}

public final class StartupTaskManager {
	private let lock = NSLock()
	private var tasks: [StartupTaskType] = []

	init() {}

	public func onStartup(run task: StartupTaskType) {
		lock.lock()
		defer { lock.unlock() }
		tasks.append(task)
	}

	/// Runs the tasks of the phase in the order in which they were added, without waiting for their promises.
	public func startAllTasks(launchOptions: [ApplicationStateLaunchOptionKey: Any]?, phase: StartupTaskExecutionPhase) {
		lock.lock()
		let tasks = self.tasks
		lock.unlock()
		for task in tasks where task.executionPhase == phase {
			_ = task.run(launchOptions: launchOptions ?? [:])
		}
	}
}
