// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The protocols that applications conform to. Their signatures come from the names applications import, which show neither
// further requirements nor constraints on Messages.Element. Two of them are limited to classes: on macOS 26.7 a value of
// either protocol type takes 16 bytes, and one of PaperKitStreamableAttachment takes 40.

import CoreGraphics
import Foundation

/// Carries the changes of a shared markup canvas between its participants.
public protocol PaperKitLiveStreamMessenger: AnyObject {
	associatedtype Messages: AsyncSequence

	var messages: Messages { get }

	func send(_ message: Data) throws
	func send(thumbnail: Data) throws
}

/// Describes the people who edit a shared markup canvas.
public protocol ParticipantDetailsDataSource: AnyObject {
	var localParticipantID: String { get }

	func name(for participantID: String) -> String
	func color(for participantID: String) -> CGColor
	func avatarImage(for participantID: String, size: CGSize) async -> CGImage
	func participantIsPresent(_ participantID: String) -> Bool
}

/// A markup attachment that several people can edit at the same time.
public protocol PaperKitStreamableAttachment {
	var liveStreamMessenger: (any PaperKitLiveStreamMessenger)? { get set }
	var participantDetailsDataSource: (any ParticipantDetailsDataSource)? { get set }
}
