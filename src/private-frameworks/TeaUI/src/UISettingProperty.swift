// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// SwiftUI property wrapper backed by a TeaSettings.Setting. GUESS throughout.

import SwiftUI
import TeaSettings

private struct SettingUpdater: Updatable {}

@propertyWrapper
public struct UISettingProperty<Value: Settable> {
	private let setting: Setting<Value>

	public init(_ setting: Setting<Value>) {
		self.setting = setting
	}

	public var wrappedValue: Value {
		get { SettingReader.shared.read(setting) }
		nonmutating set { SettingUpdater().save(setting: setting, value: newValue) }
	}

	public var projectedValue: Binding<Value> {
		let setting = self.setting
		return Binding(
			get: { SettingReader.shared.read(setting) },
			set: { SettingUpdater().save(setting: setting, value: $0) }
		)
	}
}
