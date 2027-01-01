// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for TeaSettings.framework. The framework has no public documentation, so this checks what
// Darling decided.
import Foundation
import FeatureFlags
import TeaSettings

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

enum Color: String, Settable { case red, green }

struct Client: Updatable {}

struct Flag: FeatureFlagsKey {
	var domain: StaticString { "NoSuchDomain" }
	var feature: StaticString { "NoSuchFeature" }
}

extension Settings {
	static let count = Setting("darling.test.count", defaultValue: 5, min: 0, max: 10, access: .public)
	static let color = Setting("darling.test.color", defaultValue: Color.red, domain: .standard, access: .protected)
	static let flag = Setting("darling.test.flag", defaultValue: false, domain: .standard, access: .public)
	static let state = Setting("darling.test.state", defaultValue: FeatureState.default, access: .public)
	static let other = Setting("darling.test.other", defaultValue: "a",
		domain: .domain("darling.test.suite"), access: .public)
}

let client = Client()
let defaults = UserDefaults.standard
client.reset(setting: Settings.count)
client.reset(setting: Settings.color)
client.reset(setting: Settings.flag)
client.reset(setting: Settings.state)
client.reset(setting: Settings.other)

let seenLock = NSLock()
var seen: [Int] = []
func observed() -> [Int] {
	seenLock.lock()
	defer { seenLock.unlock() }
	return seen
}

// The change notification may arrive after the setter returns.
func waitForSeen(_ count: Int) {
	let deadline = Date(timeIntervalSinceNow: 10)
	while observed().count < count && Date() < deadline {
		_ = RunLoop.current.run(mode: .default, before: Date(timeIntervalSinceNow: 0.01))
	}
}

expect(client.setting(Settings.count, { value in
	seenLock.lock()
	seen.append(value)
	seenLock.unlock()
	// A callback may write the setting that it observes.
	if value == 4 {
		client.save(setting: Settings.count, value: 6)
	}
}) == 5, "default")
expect(client.setting(Settings.count, defaultValue: 7) == 7, "caller's default")
client.save(setting: Settings.count, value: 42)
expect(defaults.integer(forKey: "darling.test.count") == 10, "saved value is clamped")
expect(client.setting(Settings.count, defaultValue: 7) == 10, "stored value wins")
waitForSeen(1)
client.save(setting: Settings.count, value: 10)
client.save(setting: Settings.count, value: 4)
waitForSeen(3)
expect(observed() == [10, 4, 6], "each change once and in order, saw \(observed())")
defaults.set("3", forKey: "darling.test.count")
expect(SettingReader.shared.read(Settings.count) == 3, "string converts like integer(forKey:)")

client.save(setting: Settings.color, value: .green)
expect(defaults.string(forKey: "darling.test.color") == "green", "raw value is stored")
expect(client.setting(Settings.color) == .green, "raw value is read")
defaults.set("blue", forKey: "darling.test.color")
expect(client.setting(Settings.color) == .red, "unknown raw value gives the default")

client.save(setting: Settings.other, value: "b")
expect(UserDefaults(suiteName: "darling.test.suite")?.string(forKey: "darling.test.other") == "b", "suite")
expect(defaults.object(forKey: "darling.test.other") == nil, "suite key stays out of the standard domain")

expect(!SettingReader.shared.isEnabled(Settings.state, with: nil), "undecided state")
expect(SettingReader.shared.isEnabled(Settings.state, with: true), "undecided state takes the fallback")

client.apply(preset: Preset(extends: [Preset(extends: [], apply: { $0.set(Settings.count, to: 1) })],
	apply: { $0.set(Settings.count, to: 2) }))
expect(client.setting(Settings.count) == 2, "a preset overrides what it extends")

func press(_ item: Groupable) {
	if case .button(_, _, let action) = item.cellStyle {
		action()
	} else {
		expect(false, "\(item.label) is not a button")
	}
}

let flags = FeatureFlags([
	FeatureFlag(Settings.flag, label: "flag", invertValue: true),
	FeatureFlag(Settings.state, label: "state"),
	FeatureFlag(Flag(), label: "system"),
])
expect(flags.items.map { $0.label } == ["flag", "state", "system"], "one entry per flag")
defaults.set(true, forKey: "darling.test.flag")
press(flags.enableAllItem(title: "all"))
expect(!client.setting(Settings.flag), "an inverted flag is enabled by false")
expect(client.setting(Settings.state) == .enabled, "enable all")

press(ResetItem(layout: [Group(title: nil, footer: nil, [
	If(true, { Page(title: "p", [Group(title: nil, footer: nil, flags.items)]) }),
])]))
expect(client.setting(Settings.state) == .default, "reset reaches nested entries")

var shown = false
let conditional = If(shown, { flags.items[0] })
shown = true
expect(conditional.isVisible, "the condition is read when asked")

let gate = SettingGroup(key: nil, defaultValue: false, access: .public)
gate.setEnabled(true)
expect(gate.isEnabled, "group without a key")

client.reset(setting: Settings.count)
expect(client.setting(Settings.count) == 5, "reset")
client.reset(setting: Settings.color)
client.reset(setting: Settings.flag)
client.reset(setting: Settings.other)

print(failures == 0 ? "ALL PASS" : "\(failures) FAILURES")
exit(failures == 0 ? 0 : 1)
