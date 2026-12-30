// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

/// A video or audio message. Darling has no store for them by default.
open class Message: NSObject {
	open var sandboxMessageFile: SandboxExtendedURL
	open var recordUUID: UUID
	open var transcript: Transcript?
	open var dateCreated: Date
	open var isSensitive: Bool
	open var mailboxType: MailboxType
	open var messageType: MessageType
	open var isFromUnknown: Bool
	open var transcriptionStatus: TranscriptionStatus
	open var sandboxThumbnailFile: SandboxExtendedURL?
	open var sandboxTranscriptFile: SandboxExtendedURL?
	open var from: String
	open var isRTT: Bool
	open var isRead: Bool
	open var callUUID: UUID
	open var duration: Double
	open var fileSize: UInt64?
	open var provider: String
	open var recipient: String?

	public override init() {
		self.sandboxMessageFile = SandboxExtendedURL()
		self.recordUUID = UUID()
		self.transcript = nil
		self.dateCreated = Date(timeIntervalSince1970: 0)
		self.isSensitive = false
		self.mailboxType = .inbox
		self.messageType = .audio
		self.isFromUnknown = false
		self.transcriptionStatus = .none
		self.sandboxThumbnailFile = nil
		self.sandboxTranscriptFile = nil
		self.from = ""
		self.isRTT = false
		self.isRead = true
		self.callUUID = UUID()
		self.duration = 0
		self.fileSize = nil
		self.provider = ""
		self.recipient = nil
		super.init()
	}
}

// GUESS: the cases and raw values (@objc Int16 / Int raw types match the measured 2-byte and 8-byte sizes).
@objc public enum MessageType: Int16 { case audio = 0, video = 1 }
@objc public enum MailboxType: Int16 { case inbox = 0, trash = 1 }
@objc public enum MessageStoreProvider: Int { case faceTime = 0, telephony = 1 }

/// Which messages to look for.
public indirect enum MessageStoreQuery: CustomStringConvertible {
	case recordUUID([UUID])
	case voicemailID([Int32])
	case and([MessageStoreQuery])
	case types([MessageType])
	case mailbox([MailboxType])
	case providers([MessageStoreProvider])

	public static func && (left: MessageStoreQuery, right: MessageStoreQuery) -> MessageStoreQuery { .and([left, right]) }

	public var description: String {
		switch self {
		case .recordUUID(let ids): return "recordUUID(\(ids.count))"
		case .voicemailID(let ids): return "voicemailID(\(ids.count))"
		case .and(let queries): return "and(\(queries.map(\.description).joined(separator: ", ")))"
		case .types(let types): return "types(\(types.count))"
		case .mailbox(let boxes): return "mailbox(\(boxes.count))"
		case .providers(let providers): return "providers(\(providers.count))"
		}
	}
}
