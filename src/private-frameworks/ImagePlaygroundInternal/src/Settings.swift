// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The app allocates these classes itself before it calls an initialiser, so their instances stay as small as they can.

public final class ServicesFetcher {
	public init() {}
}

public final class DebugSettings {
	public var servicesFetcher: ServicesFetcher?

	init() {}
}

@dynamicMemberLookup
public final class ObservableDebugSettings {
	public static let shared = ObservableDebugSettings()

	private let settings = DebugSettings()

	private init() {}

	public subscript<Value>(dynamicMember path: ReferenceWritableKeyPath<DebugSettings, Value>) -> Value {
		get { settings[keyPath: path] }
		set { settings[keyPath: path] = newValue }
	}
}
