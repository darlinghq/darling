// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

/// Runs asynchronous closures one at a time, in the order they were submitted.
public class TaskQueue: @unchecked Sendable {
	private let lock = NSLock()
	private var last: Task<Void, Never>?

	public init() {}

	@discardableResult
	public func async(priority: TaskPriority, _ operation: @escaping @Sendable () async -> ()) -> Task<Void, Never> {
		lock.lock()
		defer { lock.unlock() }
		let previous = last
		let task = Task(priority: priority) {
			await previous?.value
			await operation()
		}
		last = task
		return task
	}
}
