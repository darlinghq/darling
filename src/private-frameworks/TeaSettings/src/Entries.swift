// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import protocol FeatureFlags.FeatureFlagsKey

public enum SettingCellStyle {
	public enum ButtonStyle {
		case `default`
		case destructive
	}

	case button(ButtonStyle, [SettingAction], () -> ())
	// GUESS: no imported name; entries that are not buttons need a style too.
	case standard
}

public protocol Groupable {
	var label: String { get }
	var cellStyle: SettingCellStyle { get }
	var isEnabled: Bool { get }
	var isVisible: Bool { get }
}

extension Groupable {
	public var isVisible: Bool { true }
}

public enum ChangeBehavior {
	case `default`
}

// What a ResetItem asks of the entries of its layout.
protocol Resettable {
	func resetSettings(_ updater: Updatable)
}

extension Array where Element == Group {
	func resetSettings(_ updater: Updatable) {
		for group in self {
			for item in group.items {
				(item as? Resettable)?.resetSettings(updater)
			}
		}
	}
}

public final class Item<A: Settable>: Groupable, Resettable {
	public enum ResetBehavior {
		case reset
	}

	public enum RangeControlType {
		public enum Precision {
			case integer
			case fraction(digits: Int)
		}

		// The names show that these payloads are labeled, not the labels.
		case slider(precision: Precision)
		case stepper(step: Float)

		// GUESS: the precision of the plain slider.
		public static var slider: RangeControlType { .slider(precision: .integer) }
	}

	let setting: Setting<A>
	public let label: String
	let changeBehavior: ChangeBehavior
	let resetBehavior: ResetBehavior
	let actions: [SettingAction]
	var control: RangeControlType?

	public init(_ setting: Setting<A>, label: String, changeBehavior: ChangeBehavior, resetBehavior: ResetBehavior,
		actions: [SettingAction]) {
		self.setting = setting
		self.label = label
		self.changeBehavior = changeBehavior
		self.resetBehavior = resetBehavior
		self.actions = actions
	}

	public var cellStyle: SettingCellStyle { .standard }
	public var isEnabled: Bool { true }

	func resetSettings(_ updater: Updatable) {
		updater.reset(setting: setting)
	}
}

extension Item where A: RangeType {
	public convenience init(_ setting: Setting<A>, label: String, resetBehavior: ResetBehavior, type: RangeControlType) {
		self.init(setting, label: label, changeBehavior: .default, resetBehavior: resetBehavior, actions: [])
		control = type
	}
}

extension Item where A == String {
	public convenience init(_ setting: Setting<String>, label: String, resetBehavior: ResetBehavior,
		actions: [SettingAction]) {
		self.init(setting, label: label, changeBehavior: .default, resetBehavior: resetBehavior, actions: actions)
	}
}

extension Item where A: RawRepresentable {
	public convenience init(_ setting: Setting<A>, label: String, resetBehavior: ResetBehavior,
		actions: [SettingAction]) {
		self.init(setting, label: label, changeBehavior: .default, resetBehavior: resetBehavior, actions: actions)
	}
}

public final class PresetItem: Groupable {
	private let preset: Preset
	public let label: String
	private let actions: [SettingAction]

	public init(_ preset: Preset, label: String, actions: [SettingAction]) {
		self.preset = preset
		self.label = label
		self.actions = actions
	}

	public var cellStyle: SettingCellStyle {
		let preset = self.preset
		return .button(.default, actions, { DefaultsUpdater().apply(preset: preset) })
	}

	public var isEnabled: Bool { true }
}

public final class ResetItem: Groupable {
	private let layout: [Group]

	public init(layout: [Group]) {
		self.layout = layout
	}

	public var label: String { "Reset Settings" }

	public var cellStyle: SettingCellStyle {
		let layout = self.layout
		return .button(.destructive, [], { layout.resetSettings(DefaultsUpdater()) })
	}

	public var isEnabled: Bool { true }
}

public struct If: Groupable, Resettable {
	private let condition: () -> Bool
	private let content: Groupable

	public init(_ condition: @autoclosure @escaping () -> Bool, _ content: () -> Groupable) {
		self.condition = condition
		self.content = content()
	}

	public var label: String { content.label }
	public var cellStyle: SettingCellStyle { content.cellStyle }
	public var isEnabled: Bool { content.isEnabled }
	public var isVisible: Bool { condition() && content.isVisible }

	func resetSettings(_ updater: Updatable) {
		(content as? Resettable)?.resetSettings(updater)
	}
}

public struct Group {
	let title: String?
	let footer: String?
	let gate: SettingGroup?
	let items: [Groupable]

	public init(title: String?, footer: String?, _ items: [Groupable]) {
		self.title = title
		self.footer = footer
		gate = nil
		self.items = items
	}

	public init(title: String, footer: String?, group: SettingGroup, _ items: [Groupable]) {
		self.title = title
		self.footer = footer
		gate = group
		self.items = items
	}
}

public struct Page: Groupable, Resettable {
	public let label: String
	let groups: [Group]

	public init(title: String, _ groups: [Group]) {
		label = title
		self.groups = groups
	}

	public var cellStyle: SettingCellStyle { .standard }
	public var isEnabled: Bool { true }

	func resetSettings(_ updater: Updatable) {
		groups.resetSettings(updater)
	}
}

public struct SettingsBundle: Groupable, Resettable {
	public let label: String
	let groups: [Group]

	// GUESS: public initializer for downstream frameworks defining SettingsBundle constants.
	public init(label: String, groups: [Group] = []) {
		self.label = label
		self.groups = groups
	}

	public func callAsFunction(title: String, additionalGroups: [Group]) -> SettingsBundle {
		SettingsBundle(label: title, groups: groups + additionalGroups)
	}

	public var cellStyle: SettingCellStyle { .standard }
	public var isEnabled: Bool { true }

	func resetSettings(_ updater: Updatable) {
		groups.resetSettings(updater)
	}
}

// A flag of the system: it is listed, and cannot be changed from here.
private struct SystemFlagItem: Groupable {
	let label: String

	var cellStyle: SettingCellStyle { .standard }
	var isEnabled: Bool { false }
}

public final class FeatureFlag {
	let item: Groupable
	let enable: (PresetApplicatorType) -> ()

	public init(_ setting: Setting<Bool>, label: String, invertValue: Bool) {
		item = Item(setting, label: label, changeBehavior: .default, resetBehavior: .reset, actions: [])
		enable = { $0.set(setting, to: !invertValue) }
	}

	public init(_ setting: Setting<FeatureState>, label: String) {
		item = Item(setting, label: label, changeBehavior: .default, resetBehavior: .reset, actions: [])
		enable = { $0.set(setting, to: .enabled) }
	}

	public init(_ key: any FeatureFlagsKey, label: String) {
		item = SystemFlagItem(label: label)
		enable = { _ in }
	}
}

public final class FeatureFlags {
	private let flags: [FeatureFlag]

	public init(_ flags: [FeatureFlag]) {
		self.flags = flags
	}

	public var items: [Groupable] { flags.map { $0.item } }

	public func enableAllItem(title: String) -> Groupable {
		let flags = self.flags
		let preset = Preset(extends: []) { applicator in
			for flag in flags {
				flag.enable(applicator)
			}
		}
		return PresetItem(preset, label: title, actions: [])
	}
}
