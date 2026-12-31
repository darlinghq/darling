// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// History coalescing, fetch request, and message store controller API of
// FaceTimeMessageStore.framework. Names and signatures come from application
// import records; fallback cases, defaults, and empty-store behavior are GUESS.

import CallHistory
import Contacts
import Foundation

// GUESS: cases beyond imported type name.
public enum TranscriptionStatus: Equatable, Hashable {
	case none
	case pending
	case completed
	case failed
}

open class SandboxExtendedURL: NSObject {
	open var sandboxResolvedURL: NSURL?

	public init(sandboxResolvedURL: NSURL? = nil) {
		self.sandboxResolvedURL = sandboxResolvedURL
		super.init()
	}
}

public struct MessageFetchOptions: OptionSet, Hashable {
	public let rawValue: Int
	public init(rawValue: Int) { self.rawValue = rawValue }
	public static var includeProtectedApps: MessageFetchOptions { MessageFetchOptions(rawValue: 1 << 0) }
}

public enum MessageKey: Equatable, Hashable {
	case dateCreated
}

public enum MessageSortOrder: Equatable, Hashable {
	case descending
	// GUESS: companion case beyond imported .descending.
	case ascending
}

open class MessageUpdate {
	public let recordUUID: UUID
	public let callUUID: UUID?
	public let conversationID: UUID?
	public let from: String?
	public let provider: MessageStoreProvider?
	public let isRead: Bool?
	public let duration: Double?
	public let mailboxType: MailboxType?
	public let recipient: String?
	public let transcriptionStatus: TranscriptionStatus?
	public let isRTT: Bool?
	public let transcriptURL: URL?
	public let simID: String?
	public let undelete: Bool

	public init(
		recordUUID: UUID, callUUID: UUID? = nil, conversationID: UUID? = nil,
		from: String? = nil, provider: MessageStoreProvider? = nil, isRead: Bool? = nil,
		duration: Double? = nil, mailboxType: MailboxType? = nil, recipient: String? = nil,
		transcriptionStatus: TranscriptionStatus? = nil, isRTT: Bool? = nil,
		transcriptURL: URL? = nil, simID: String? = nil, undelete: Bool = false
	) {
		self.recordUUID = recordUUID; self.callUUID = callUUID; self.conversationID = conversationID
		self.from = from; self.provider = provider; self.isRead = isRead; self.duration = duration
		self.mailboxType = mailboxType; self.recipient = recipient
		self.transcriptionStatus = transcriptionStatus; self.isRTT = isRTT
		self.transcriptURL = transcriptURL; self.simID = simID; self.undelete = undelete
	}
}

public struct MessageStoreFetchRequest {
	public enum QuerySearchType: Equatable, Hashable {
		case sorted(MessageKey, MessageSortOrder)
		case unsorted
	}

	public let query: MessageStoreQuery
	public let sortType: QuerySearchType
	public let options: MessageFetchOptions
	public let pageSize: Int
	public let page: Int
	public let originatingBundleID: String?

	public init(
		query: MessageStoreQuery, sortType: QuerySearchType, options: MessageFetchOptions,
		pageSize: Int, page: Int, originatingBundleID: String?
	) {
		self.query = query; self.sortType = sortType; self.options = options
		self.pageSize = pageSize; self.page = page; self.originatingBundleID = originatingBundleID
	}
}

// GUESS: class-bound delegate (16-byte vs 40-byte existential layout not yet measured on macOS 26).
public protocol MessageStoreControllerDelegate: AnyObject {}

// GUESS: the store is empty; changing and deleting succeed and do nothing.
public final class MessageStoreController {
	public init() {}
	public func getMessages(fetchRequest: MessageStoreFetchRequest) async throws -> [Message] { [] }
	public func deleteMessages(query: MessageStoreQuery) async throws {}
	public func removeDelegate(_ delegate: any MessageStoreControllerDelegate) {}
	public func updateMessages(_ updates: [MessageUpdate]) async throws {}
}

public struct Transcript: Equatable {
	public let text: String
	public init(text: String) { self.text = text }
}

public enum HistoryItem: Equatable {
	case recentCall(CallHistory.RecentCall)
	case message(Message)

	public var handles: Set<CallHistory.Handle> {
		switch self {
		case .recentCall(let call): return call.remoteParticipantHandles
		case .message(let msg):
			return msg.from.isEmpty ? [] : [CallHistory.Handle(type: .unknown, value: msg.from)]
		}
	}

	public var uniqueID: UUID {
		switch self {
		case .recentCall(let call): return call.uniqueID
		case .message(let msg): return msg.recordUUID
		}
	}

	public static func == (lhs: HistoryItem, rhs: HistoryItem) -> Bool {
		switch (lhs, rhs) {
		case (.recentCall(let a), .recentCall(let b)): return a == b
		case (.message(let a), .message(let b)): return a === b || a.recordUUID == b.recordUUID
		default: return false
		}
	}
}

public struct ParticipantKey: Equatable, Hashable {
	public let rawValue: String
	public init(rawValue: String = "") { self.rawValue = rawValue }
}

public struct Person: Equatable, Hashable {
	public let handles: Set<CallHistory.Handle>
	public let contacts: [CNContact]

	public init(handles: Set<CallHistory.Handle> = [], contacts: [CNContact] = []) {
		self.handles = handles
		self.contacts = contacts
	}

	public static func == (lhs: Person, rhs: Person) -> Bool { lhs.handles == rhs.handles }
	public func hash(into hasher: inout Hasher) { hasher.combine(handles) }
}

public struct GroupedHistoryItem: Equatable {
	public let mostRecentItem: HistoryItem
	public let key: ParticipantKey
	public let date: Date
	public let items: [HistoryItem]
	public let people: Set<Person>
	public let uniqueID: UUID

	public init(
		mostRecentItem: HistoryItem, key: ParticipantKey, date: Date,
		items: [HistoryItem], people: Set<Person>, uniqueID: UUID
	) {
		self.mostRecentItem = mostRecentItem; self.key = key; self.date = date
		self.items = items; self.people = people; self.uniqueID = uniqueID
	}

	public func filtered(matching predicate: (HistoryItem) -> Bool) -> GroupedHistoryItem? {
		let kept = items.filter(predicate)
		guard let first = kept.first else { return nil }
		func itemDate(_ item: HistoryItem) -> Date {
			switch item {
			case .recentCall(let call): return call.date
			case .message(let msg): return msg.dateCreated
			}
		}
		var newest = first
		var newestDate = itemDate(first)
		for item in kept.dropFirst() {
			let d = itemDate(item)
			if d > newestDate {
				newest = item
				newestDate = d
			}
		}
		let keptDate = newest == mostRecentItem ? date : newestDate
		return GroupedHistoryItem(
			mostRecentItem: newest, key: key, date: keptDate, items: kept, people: people, uniqueID: uniqueID
		)
	}
}

public enum HistoryChangeEvent: CustomStringConvertible {
	case contactsChanged([GroupedHistoryItem])
	case finishedInitialBatch
	case finishedInitialFetch
	case deleted(Set<ParticipantKey>)
	case updated([GroupedHistoryItem])
	case inserted([GroupedHistoryItem])

	public var description: String {
		switch self {
		case .contactsChanged(let items): return "contactsChanged(\(items.count))"
		case .finishedInitialBatch: return "finishedInitialBatch"
		case .finishedInitialFetch: return "finishedInitialFetch"
		case .deleted(let keys): return "deleted(\(keys.count))"
		case .updated(let items): return "updated(\(items.count))"
		case .inserted(let items): return "inserted(\(items.count))"
		}
	}
}

public struct VersionedChange {
	public let events: [HistoryChangeEvent]
	public let version: UInt64

	public init(events: [HistoryChangeEvent], version: UInt64) {
		self.events = events
		self.version = version
	}
}

// GUESS: there is no history: one initial change with no groups, and the delete and mark calls do nothing.
public actor HistoryCoalescingManager {
	public var currentGroups: [GroupedHistoryItem] = []
	public var currentVersion: UInt64 = 1
	public var historyChanges: AsyncThrowingStream<VersionedChange, Error> {
		let v = currentVersion
		return AsyncThrowingStream { continuation in
			continuation.yield(VersionedChange(events: [.finishedInitialBatch, .finishedInitialFetch], version: v))
			continuation.finish()
		}
	}

	public init(
		keyDescriptors: [CNKeyDescriptor],
		messageRequest: MessageStoreFetchRequest,
		callRequest: CallHistory.CallFetchRequest,
		pageSize: Int,
		contactStore: CNContactStore?
	) {}

	public func getDidPerformInitialBatch() async -> Bool { true }
}

extension HistoryCoalescingManager {
	public func refreshContacts() throws {}
	public func deleteMessages(uniqueIDs: [UUID]) async throws {}
	public func deleteRecentCalls(uniqueIDs: [UUID]) async throws -> Int { 0 }
	public func markMessagesAsRead(with uniqueIDs: [UUID]) async throws {}
	public func saveToPhotoLibrary(_ uniqueIDs: [UUID]) async throws {}
	public func deleteAllRecentCalls() async throws -> Int { 0 }
	public func markRecentCallsAsRead() async throws {}
}
