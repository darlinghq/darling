// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Combine
@preconcurrency import Foundation
import os
import QuartzCore

// MARK: - Logger Extensions

public extension Logger {
	static let accessibility = Logger(subsystem: "com.apple.ScreenSharingKit", category: "accessibility")
	static let app = Logger(subsystem: "com.apple.ScreenSharingKit", category: "app")
	static let dnd = Logger(subsystem: "com.apple.ScreenSharingKit", category: "dnd")
	static let hid = Logger(subsystem: "com.apple.ScreenSharingKit", category: "hid")
	static let rti = Logger(subsystem: "com.apple.ScreenSharingKit", category: "rti")

	func debugMarker(_ message: String?, file: String = #file, line: Int = #line, function: String = #function) {
		_ = (message, file, line, function)
	}

	func logMarker(_ message: String?, file: String = #file, line: Int = #line, function: String = #function) {
		_ = (message, file, line, function)
	}

	func errorMarker(_ error: any Error, file: String = #file, line: Int = #line, function: String = #function) {
		_ = (error, file, line, function)
	}
}

// MARK: - Task Timeout Extensions

public extension Task where Failure == any Error {
	static func withTimeout<C: Clock>(
		priority: TaskPriority? = nil,
		duration: C.Duration,
		clock: C,
		operation: @escaping @Sendable () async throws -> Success
	) async throws -> Success {
		if UserDefaults.standard.bool(forKey: TaskTimeoutsDisabledKey) {
			return try await operation()
		}
		return try await withThrowingTaskGroup(of: Success.self) { group in
			group.addTask(priority: priority) {
				try await operation()
			}
			group.addTask(priority: priority) {
				do {
					try await clock.sleep(for: duration, tolerance: nil)
				} catch is CancellationError {
					throw TaskTimeoutError.cancelled
				}
				throw TaskTimeoutError.timedOut
			}
			defer { group.cancelAll() }
			guard let first = try await group.next() else {
				throw TaskTimeoutError.cancelled
			}
			return first
		}
	}

	@discardableResult
	init<C: Clock>(
		priority: TaskPriority? = nil,
		duration: C.Duration,
		clock: C,
		operation: @escaping @Sendable () async throws -> Success
	) {
		self = Task<Success, any Error>(priority: priority) {
			try await Task<Success, any Error>.withTimeout(
				priority: priority,
				duration: duration,
				clock: clock,
				operation: operation
			)
		}
	}
}

// MARK: - Runtime Helpers

open class GuaranteedCalledCompletion {
	private let state: OSAllocatedUnfairLock<(() -> Void)?>

	public init(wrappedValue: (() -> Void)?) {
		self.state = OSAllocatedUnfairLock(initialState: wrappedValue)
	}

	private func invokeOnce() {
		let block = state.withLock { current -> (() -> Void)? in
			let fn = current
			current = nil
			return fn
		}
		block?()
	}

	open func call() {
		invokeOnce()
	}

	deinit {
		invokeOnce()
	}
}

open class ActivityAssertionManager {
	public final class Assertion {
		private let releaseBlock: OSAllocatedUnfairLock<(() -> Void)?>

		internal init(onRelease: @escaping () -> Void) {
			self.releaseBlock = OSAllocatedUnfairLock(initialState: onRelease)
		}

		deinit {
			let fn = releaseBlock.withLock { current -> (() -> Void)? in
				let block = current
				current = nil
				return block
			}
			fn?()
		}
	}

	private struct State {
		var count: Int = 0
		var lastPublished: Bool = false
		var isDraining: Bool = false
	}

	private let state = OSAllocatedUnfairLock<State>(initialState: State())
	private let subject = CurrentValueSubject<Bool, Never>(false)

	public init() {}

	public final var occurringActivityPublisher: AnyPublisher<Bool, Never> {
		subject.eraseToAnyPublisher()
	}

	private func updateCount(delta: Int) {
		let shouldDrain = state.withLock { s -> Bool in
			s.count = max(0, s.count + delta)
			if s.isDraining {
				return false
			}
			s.isDraining = true
			return true
		}
		guard shouldDrain else { return }
		while true {
			let nextToSend = state.withLock { s -> Bool? in
				let target = s.count > 0
				if target != s.lastPublished {
					s.lastPublished = target
					return target
				}
				s.isDraining = false
				return nil
			}
			guard let value = nextToSend else { break }
			subject.send(value)
		}
	}

	open func takeAssertion() -> Assertion {
		updateCount(delta: 1)
		return Assertion { [weak self] in
			self?.updateCount(delta: -1)
		}
	}
}

open class HIDDebugInfo {
	private struct Counts {
		var nsEvents: Int = 0
		var hidReports: Int = 0
		var inputDevices: [UInt64] = []
	}

	private let counts = OSAllocatedUnfairLock<Counts>(initialState: Counts())

	public init() {}

	open func receivedNSEvent() {
		counts.withLock { $0.nsEvents += 1 }
	}

	open func updatedHIDInputDevices(_ deviceIDs: [UInt64]) {
		counts.withLock { $0.inputDevices = deviceIDs }
	}

	open func receivedHIDReportForServiceID(_ serviceID: UInt64) {
		_ = serviceID
		counts.withLock { $0.hidReports += 1 }
	}
}

open class TelemetryProvider {
	private let counter = OSAllocatedUnfairLock<UInt64>(initialState: 1)

	public init() {}

	open func sendTelemetry(event: TelemetryEvent, payload: [String: Any]?) {
		_ = (event, payload)
	}

	open func signpost(_ code: SignpostCode, _ identifier: UInt64) {
		_ = (code, identifier)
	}

	public final func signpostEventIfNeeded(_ code: SignpostCode, _ event: NSEvent) -> UInt64? {
		_ = (code, event)
		return counter.withLock { val in
			let next = val
			val &+= 1
			return next
		}
	}
}

open class CAPackageViewLayer: CALayer {
	private var _packageLayer: CALayer?

	open var packageLayer: CALayer? {
		get { _packageLayer }
		set {
			guard _packageLayer !== newValue, newValue !== self else { return }
			if _packageLayer?.superlayer === self {
				_packageLayer?.removeFromSuperlayer()
			}
			_packageLayer = newValue
			if let newValue {
				addSublayer(newValue)
			}
		}
	}
}
