// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

public struct ContainerDefinition: Hashable, Sendable {
	public let containerId: String
	public let name: String

	public init(containerId: String, name: String) {
		self.containerId = containerId
		self.name = name
	}
}
