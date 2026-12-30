// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

/// A video or audio message. Darling has no store for them, so nothing makes one.
open class Message: NSObject {}

// GUESS: the cases and raw values (@objc Int16 / Int raw types match the measured 2-byte and 8-byte sizes).
@objc public enum MessageType: Int16 { case audio = 0, video = 1 }
@objc public enum MailboxType: Int16 { case inbox = 0, trash = 1 }
@objc public enum MessageStoreProvider: Int { case faceTime = 0, telephony = 1 }

/// Which messages to look for.
public indirect enum MessageStoreQuery {
	case recordUUID([UUID])
	case voicemailID([Int32])
	case and([MessageStoreQuery])
	case types([MessageType])
	case mailbox([MailboxType])
	case providers([MessageStoreProvider])

	public static func && (left: MessageStoreQuery, right: MessageStoreQuery) -> MessageStoreQuery { .and([left, right]) }
}
