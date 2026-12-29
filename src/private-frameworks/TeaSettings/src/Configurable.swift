// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public protocol Configurable {
	func setting<A: Settable>(_ setting: Setting<A>) -> A
	func setting<A: Settable>(_ setting: Setting<A>, defaultValue: A?) -> A
	func setting<A: Settable>(_ setting: Setting<A>, _ onChange: @escaping (A) -> ()) -> A
	func setting<A: Settable>(_ setting: Setting<A>, defaultValue: A?, _ onChange: @escaping (A) -> ()) -> A
}

extension Configurable {
	public func setting<A: Settable>(_ setting: Setting<A>) -> A {
		setting.value
	}

	// GUESS: the argument replaces the setting's own default, a stored value wins over both.
	public func setting<A: Settable>(_ setting: Setting<A>, defaultValue: A?) -> A {
		setting.storedValue ?? defaultValue ?? setting.defaultValue
	}

	public func setting<A: Settable>(_ setting: Setting<A>, _ onChange: @escaping (A) -> ()) -> A {
		observe(setting, defaultValue: nil, onChange)
	}

	public func setting<A: Settable>(_ setting: Setting<A>, defaultValue: A?, _ onChange: @escaping (A) -> ()) -> A {
		observe(setting, defaultValue: defaultValue, onChange)
	}
}

// GUESS: returns the current value and calls `onChange` after later changes of it in this process.
// No name hands out a token, so an observer lasts as long as the process. The callback runs on a thread
// that posted a change, not necessarily the caller's.
private func observe<A: Settable>(_ setting: Setting<A>, defaultValue: A?, _ onChange: @escaping (A) -> ()) -> A {
	let read = { setting.storedValue ?? defaultValue ?? setting.defaultValue }
	let lock = NSLock()
	let initial = read()
	var last = initial
	var delivering = false
	var pending = false
	_ = NotificationCenter.default.addObserver(forName: NSNotificationName.NSUserDefaultsDidChange, object: nil, queue: nil) { _ in
		// One thread at a time reads and delivers, so that an older value never follows a newer one. A change
		// that arrives meanwhile, also one made by the callback, makes that thread read again. No lock is
		// held while reading or calling.
		lock.lock()
		pending = true
		if delivering {
			lock.unlock()
			return
		}
		delivering = true
		while pending {
			pending = false
			lock.unlock()
			let value = read()
			if value != last {
				last = value
				onChange(value)
			}
			lock.lock()
		}
		delivering = false
		lock.unlock()
	}
	return initial
}

public protocol Updatable: Configurable {
	func save<A: Settable>(setting: Setting<A>, value: A)
	func reset<A: Settable>(setting: Setting<A>)
	func apply(preset: Preset)
}

extension Updatable {
	public func save<A: Settable>(setting: Setting<A>, value: A) {
		setting.defaults.set(setting.clamp(value).toData(), forKey: setting.key)
	}

	public func reset<A: Settable>(setting: Setting<A>) {
		setting.defaults.removeObject(forKey: setting.key)
	}

	public func apply(preset: Preset) {
		preset.run(Applicator(target: self))
	}
}

// What the buttons of the entries below write through.
struct DefaultsUpdater: Updatable {}

public protocol PresetApplicatorType {
	func set<A: Settable>(_ setting: Setting<A>, to value: A)
}

public protocol PresetManagerType {}

private struct Applicator: PresetApplicatorType {
	let target: Updatable

	func set<A: Settable>(_ setting: Setting<A>, to value: A) {
		target.save(setting: setting, value: value)
	}
}

public final class Preset {
	private let parents: [Preset]
	private let body: (PresetApplicatorType) -> ()

	public init(extends parents: [Preset], apply body: @escaping (PresetApplicatorType) -> ()) {
		self.parents = parents
		self.body = body
	}

	// GUESS: the extended presets apply first, so that this one overrides them.
	func run(_ applicator: PresetApplicatorType) {
		for parent in parents {
			parent.run(applicator)
		}
		body(applicator)
	}
}

public class SettingAction {
	public enum PostInstruction {
		case killProcess
	}

	let title: String
	let handler: ((Updatable) -> ())?
	var instruction: PostInstruction?

	public init(_ title: String, _ handler: ((Updatable) -> ())?) {
		self.title = title
		self.handler = handler
	}

	public func then(_ instruction: PostInstruction) -> SettingAction {
		let action = SettingAction(title, handler)
		action.instruction = instruction
		return action
	}
}

public final class SettingActions {
	public static var restart: SettingAction {
		SettingAction("Restart", nil).then(.killProcess)
	}
}

public final class Presets {}
