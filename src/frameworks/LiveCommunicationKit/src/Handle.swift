// Copyright (C) 2026 Darling Team
// SPDX-License-Identifier: GPL-3.0-or-later

/// A way to reach a participant of a conversation, such as a phone number or an email address.
public struct Handle: Codable, Hashable, Sendable {
	// QUIRK: the raw values are not documented. An archive of a handle has them.
	// Evidence: black-box observation of a Mac Catalyst program on macOS 26.7.3 (tier 2).
	// Test: tests/src/livecommunicationkit_handle.swift
	public enum Kind: Int, Codable, Hashable, Sendable {
		case generic = 1
		case phoneNumber = 2
		case emailAddress = 3
	}

	public var type: Kind
	public var value: String
	/// The name that people see.
	public var displayName: String

	/// Without a display name, the handle shows `value`. It keeps that name when `value` changes later.
	public init(type: Kind, value: String, displayName: String? = nil) {
		self.type = type
		self.value = value
		self.displayName = displayName ?? value
	}
}
