// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Background fetches, remote notifications and events. There is no server to fetch from or to notify us.
// GUESS throughout.

import Foundation

// GUESS: no requirement is among the imported names.
public protocol BackgroundTaskManagerType {}

public enum BackgroundFetchResult {
	case newData
	case noData
}

public final class BackgroundFetchManager {
	init() {}

	public func performBackgroundFetch() -> Promise<BackgroundFetchResult> {
		Promise(value: .noData)
	}
}

public enum RemoteNotificationFetchResult {
	case newData
	case noData
	case failed
}

public final class RemoteNotificationManager {
	init() {}

	public func handleRemoteNotification(userInfo: [AnyHashable: Any]) -> Promise<RemoteNotificationFetchResult> {
		Promise(value: .noData)
	}

	/// The manager does not know whether the application is active, so the block runs at the next turn of the
	/// main queue.
	public func whenActive(block: @escaping () -> ()) {
		asyncMain(block: block)
	}
}

public struct EventTriggerBehavior: OptionSet {
	public let rawValue: Int

	public init(rawValue: Int) {
		self.rawValue = rawValue
	}

	public static var eager: EventTriggerBehavior { EventTriggerBehavior(rawValue: 1) }
	public static var onlyOnce: EventTriggerBehavior { EventTriggerBehavior(rawValue: 2) }
	public static var all: EventTriggerBehavior { [.eager, .onlyOnce] }
}

// Stub: nothing that makes an event happen is among the imported names, so the blocks never run.
public class EventManager<Event: Hashable> {
	init() {}

	public func trigger(on event: Event, behavior: EventTriggerBehavior, block: @escaping () -> ()) {
		logStub("trigger(on:behavior:block:)", in: Self.self)
	}

	public func trigger(on events: Set<Event>, behavior: EventTriggerBehavior, block: @escaping () -> ()) {
		logStub("trigger(on:behavior:block:)", in: Self.self)
	}
}
