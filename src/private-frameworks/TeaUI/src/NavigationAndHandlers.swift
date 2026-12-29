// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Navigation, shortcut/user-activity routing, card presentation, debounce, and JSON text display.
// GUESS throughout.

import Dispatch
import Foundation
import TeaFoundation
import UIKit

public protocol Navigator {
	associatedtype Act
	func navigate(to act: Act) throws
}

extension Navigator {
	// GUESS: forwards to navigate(to:).
	public func navigateWithoutAnimation(to act: Act) throws {
		try navigate(to: act)
	}
}

public struct AnyNavigator<Act>: Navigator {
	private let navigateImpl: (Act) throws -> Void

	public init<Base: Navigator>(base: Base) where Base.Act == Act {
		self.navigateImpl = { try base.navigate(to: $0) }
	}

	public func navigate(to act: Act) throws {
		try navigateImpl(act)
	}
}

open class StackNavigator<Act>: Navigator {
	private let lock = NSLock()
	private var startClosures: [(Act) -> Void] = []

	public init() {}

	open func onNavigationStart(closure: @escaping (Act) -> Void) {
		lock.lock()
		startClosures.append(closure)
		lock.unlock()
	}

	open func navigate(to act: Act) throws {
		lock.lock()
		let closures = startClosures
		lock.unlock()
		for closure in closures {
			closure(act)
		}
	}
}

public struct AppURLContext {
	public init() {}
}

public enum URLHandlerRoute {
	case sceneConnect
	case userActivity
	case openURL
}

public struct ShortcutItemHandlerMatch {
	public init() {}
}

public struct ShortcutItemHandlerPattern {
	let predicate: ((UIApplicationShortcutItem) -> Bool)?

	public init(predicate: ((UIApplicationShortcutItem) -> Bool)?) {
		self.predicate = predicate
	}
}

public protocol ShortcutItemHandlerType {
	var patterns: [ShortcutItemHandlerPattern] { get }
	func handle(shortcutItem: UIApplicationShortcutItem, for match: ShortcutItemHandlerMatch) -> Bool
}

public final class ShortcutItemHandlerManager {
	private let lock = NSLock()
	private var handlers: [ShortcutItemHandlerType] = []

	public init() {}

	public func add(_ handler: ShortcutItemHandlerType) {
		lock.lock()
		handlers.append(handler)
		lock.unlock()
	}

	// GUESS: dispatches to the first registered handler whose pattern predicate matches (nil predicate matches all).
	public func handle(shortcutItem: UIApplicationShortcutItem) -> Bool {
		lock.lock()
		let snapshot = handlers
		lock.unlock()
		for handler in snapshot {
			for pattern in handler.patterns {
				if pattern.predicate?(shortcutItem) ?? true {
					if handler.handle(shortcutItem: shortcutItem, for: ShortcutItemHandlerMatch()) {
						return true
					}
				}
			}
		}
		return false
	}
}

public final class UserActivityHandlerManager {
	public init() {}

	// GUESS: no handlers are registered through imported API, so returns false / Promise(value: false).
	public func handle(userActivity: NSUserActivity) -> Bool {
		false
	}

	public func handleAsync(userActivity: NSUserActivity) -> Promise<Bool> {
		Promise(value: false)
	}
}

public enum CardViewPresentationState {
	case expanded
}

public final class Debounce<Result> {
	private let lock = NSLock()
	private let delay: Double
	private let block: () -> Result
	private var pendingWork: DispatchWorkItem?
	private var generation: UInt64 = 0

	public init(delay: Double, block: @escaping () -> Result) {
		self.delay = delay
		self.block = block
	}

	deinit {
		lock.lock()
		generation &+= 1
		let work = pendingWork
		pendingWork = nil
		lock.unlock()
		work?.cancel()
	}

	// GUESS: cancels any prior scheduled execution and runs block + finished after delay on the main queue.
	public func run(finished: @escaping () -> Void) {
		lock.lock()
		generation &+= 1
		let myGen = generation
		let previous = pendingWork
		let item = DispatchWorkItem { [weak self] in
			guard let self = self else { return }
			self.lock.lock()
			guard self.generation == myGen else {
				self.lock.unlock()
				return
			}
			self.pendingWork = nil
			self.lock.unlock()
			_ = self.block()
			finished()
		}
		pendingWork = item
		lock.unlock()
		previous?.cancel()
		let interval = (delay.isFinite && delay > 0) ? delay : 0
		DispatchQueue.main.asyncAfter(deadline: .now() + interval, execute: item)
	}
}

private struct AnyEncodable: Encodable {
	private let encodeImpl: (Encoder) throws -> Void

	init(_ value: Encodable) {
		self.encodeImpl = value.encode(to:)
	}

	func encode(to encoder: Encoder) throws {
		try encodeImpl(encoder)
	}
}

public struct JSONText {
	let text: String

	// GUESS: pretty-prints the Encodable payload as UTF-8 JSON, falling back to String(describing:).
	public init(_ encodable: Encodable) {
		let encoder = JSONEncoder()
		encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
		if let data = try? encoder.encode(AnyEncodable(encodable)),
		   let rendered = String(data: data, encoding: .utf8) {
			self.text = rendered
		} else {
			self.text = String(describing: encodable)
		}
	}
}

open class JSONTextViewController: UIViewController {
	private let jsonText: JSONText

	public init(jsonText: JSONText) {
		self.jsonText = jsonText
		super.init(nibName: nil, bundle: nil)
	}

	@available(*, unavailable)
	public required init?(coder: NSCoder) {
		fatalError("init(coder:) is unavailable")
	}
}
