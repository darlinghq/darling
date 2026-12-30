// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// History coalescing, fetch request, and message store controller tests for
// FaceTimeMessageStore.framework (unmeasured on macOS 26; verifies ABI exports,
// filtering, Equatable/Hashable/CustomStringConvertible, and async actor flow).

import CallHistory
import Contacts
import FaceTimeMessageStore
import Foundation

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

private final class DummyDelegate: MessageStoreControllerDelegate {}

@main struct Test {
	static func main() async {
		let blank = Message()
		expect(blank.from.isEmpty && blank.provider.isEmpty && blank.duration == 0
			&& blank.transcript == nil && blank.recipient == nil && blank.fileSize == nil
			&& !blank.isSensitive && !blank.isFromUnknown && !blank.isRTT && blank.isRead
			&& blank.mailboxType == .inbox && blank.messageType == .audio
			&& blank.transcriptionStatus == .none && blank.sandboxThumbnailFile == nil
			&& blank.sandboxTranscriptFile == nil && blank.sandboxMessageFile.sandboxResolvedURL == nil,
			"Message default init sets expected empty defaults")
		expect(HistoryItem.message(blank).handles.isEmpty, "HistoryItem.message empty from yields empty handles")

		let msg = Message()
		let url = NSURL(string: "file:///tmp/test")
		let msgDate = Date(timeIntervalSince1970: 1700000500)
		msg.sandboxMessageFile = SandboxExtendedURL(sandboxResolvedURL: url)
		msg.transcript = Transcript(text: "hello")
		msg.dateCreated = msgDate
		msg.from = "+15555550100"
		msg.duration = 12.5
		msg.fileSize = 4096
		msg.provider = "FaceTime"
		msg.recipient = "user@example.com"
		expect(msg.sandboxMessageFile.sandboxResolvedURL === url && msg.transcript == Transcript(text: "hello")
			&& msg.transcript != Transcript(text: "other") && msg.from == "+15555550100"
			&& msg.duration == 12.5 && msg.fileSize == 4096 && msg.provider == "FaceTime"
			&& msg.recipient == "user@example.com" && msg.dateCreated == msgDate,
			"Message and SandboxExtendedURL properties round-trip")

		let opts: MessageFetchOptions = [.includeProtectedApps]
		expect(opts.contains(.includeProtectedApps) && !MessageFetchOptions().contains(.includeProtectedApps),
			"MessageFetchOptions SetAlgebra behavior")

		let query = MessageStoreQuery.types([.video]) && MessageStoreQuery.mailbox([.inbox])
		expect(!query.description.isEmpty, "MessageStoreQuery CustomStringConvertible non-empty")

		let fetchReq = MessageStoreFetchRequest(
			query: query, sortType: .sorted(.dateCreated, .descending), options: opts,
			pageSize: 50, page: 0, originatingBundleID: "com.example.test"
		)
		let unsortedReq = MessageStoreFetchRequest(
			query: query, sortType: .unsorted, options: [], pageSize: 10, page: 1, originatingBundleID: nil
		)
		expect(fetchReq.pageSize == 50 && fetchReq.page == 0 && fetchReq.originatingBundleID == "com.example.test"
			&& unsortedReq.sortType == .unsorted && fetchReq.sortType != unsortedReq.sortType,
			"MessageStoreFetchRequest and QuerySearchType round-trip")

		let recID = UUID(), callUUID = UUID(), convID = UUID()
		let tURL = URL(string: "file:///tmp/t.txt")
		let upd = MessageUpdate(
			recordUUID: recID, callUUID: callUUID, conversationID: convID, from: "+1555",
			provider: .faceTime, isRead: true, duration: 9.5, mailboxType: .trash, recipient: "r@example.com",
			transcriptionStatus: .completed, isRTT: true, transcriptURL: tURL, simID: "sim1", undelete: true
		)
		expect(upd.recordUUID == recID && upd.callUUID == callUUID && upd.conversationID == convID
			&& upd.from == "+1555" && upd.provider == .faceTime && upd.isRead == true && upd.duration == 9.5
			&& upd.mailboxType == .trash && upd.recipient == "r@example.com"
			&& upd.transcriptionStatus == .completed && upd.isRTT == true && upd.transcriptURL == tURL
			&& upd.simID == "sim1" && upd.undelete,
			"MessageUpdate stores all 14 fields")

		let controller = MessageStoreController()
		controller.removeDelegate(DummyDelegate())
		do {
			let msgs = try await controller.getMessages(fetchRequest: fetchReq)
			try await controller.deleteMessages(query: query)
			try await controller.updateMessages([upd])
			expect(msgs.isEmpty, "MessageStoreController empty-store async operations succeed")
		} catch {
			expect(false, "MessageStoreController unexpected error: \(error)")
		}

		let handle = Handle(type: .phoneNumber, value: "+15555550100")
		let otherHandle = Handle(type: .emailAddress, value: "other@example.com")
		let callDate = Date(timeIntervalSince1970: 1700000100)
		let call = RecentCall(callStatus: .missed, serviceProvider: .faceTime, remoteParticipantHandles: [handle], date: callDate)
		let itemCall = HistoryItem.recentCall(call)
		let itemMsg = HistoryItem.message(msg)
		let sameIDMsg = Message(); sameIDMsg.recordUUID = msg.recordUUID
		expect(itemCall.uniqueID == call.uniqueID && itemCall.handles == [handle]
			&& itemMsg.uniqueID == msg.recordUUID && itemMsg.handles == [Handle(type: .unknown, value: "+15555550100")]
			&& itemMsg == .message(sameIDMsg) && itemMsg != .message(blank) && itemCall != itemMsg,
			"HistoryItem uniqueID, handles, and Equatable")

		let key1 = ParticipantKey(rawValue: "k1"), key2 = ParticipantKey(rawValue: "k2")
		expect(key1 == ParticipantKey(rawValue: "k1") && key1 != key2 && Set([key1, key1, key2]).count == 2,
			"ParticipantKey Equatable/Hashable")

		let p1 = Person(handles: [handle], contacts: [CNContact()])
		let p2 = Person(handles: [handle], contacts: [CNContact()])
		let pOther = Person(handles: [otherHandle], contacts: [])
		expect(p1 == p2 && p1 != pOther && Set([p1, p2, pOther]).count == 2
			&& p1.handles == [handle] && p1.contacts.count == 1,
			"Person Equatable/Hashable and getters")

		let gid = UUID()
		let newerDate = Date(timeIntervalSince1970: 1700000900)
		let newerCall = RecentCall(callStatus: .connectedOutgoing, serviceProvider: .faceTime, date: newerDate)
		let itemNewer = HistoryItem.recentCall(newerCall)
		let group = GroupedHistoryItem(
			mostRecentItem: itemNewer, key: key1, date: newerDate,
			items: [itemCall, itemMsg, itemNewer], people: [p1], uniqueID: gid
		)
		let groupCopy = GroupedHistoryItem(
			mostRecentItem: itemNewer, key: key1, date: newerDate,
			items: [itemCall, itemMsg, itemNewer], people: [p1], uniqueID: gid
		)
		let withoutNewer = group.filtered { $0 != itemNewer }
		let emptyFilter = group.filtered { _ in false }
		expect(group == groupCopy && group != withoutNewer && emptyFilter == nil
			&& withoutNewer?.items.count == 2 && withoutNewer?.mostRecentItem == itemMsg
			&& withoutNewer?.date == msgDate,
			"GroupedHistoryItem Equatable and filtered(matching:) date/mostRecentItem selection")

		let events: [HistoryChangeEvent] = [
			.inserted([group]), .updated([group]), .deleted([key1]),
			.contactsChanged([group]), .finishedInitialBatch, .finishedInitialFetch,
		]
		expect(events.allSatisfy { !$0.description.isEmpty }, "HistoryChangeEvent descriptions non-empty")

		let mgr = HistoryCoalescingManager(
			keyDescriptors: [], messageRequest: fetchReq,
			callRequest: CallFetchRequest(predicate: .serviceProviders([.faceTime]), originatingBundleID: nil),
			pageSize: 50, contactStore: nil
		)
		let initialGroups = await mgr.currentGroups
		let initialVersion = await mgr.currentVersion
		let didBatch = await mgr.getDidPerformInitialBatch()
		expect(initialGroups.isEmpty && initialVersion >= 1 && didBatch, "HistoryCoalescingManager initial state")
		var sawBatch = false, sawFetch = false, versionMatches = false
		do {
			for try await change in await mgr.historyChanges {
				if change.version == initialVersion { versionMatches = true }
				for ev in change.events {
					if case .finishedInitialBatch = ev { sawBatch = true }
					if case .finishedInitialFetch = ev { sawFetch = true }
				}
			}
			try await mgr.refreshContacts()
			try await mgr.deleteMessages(uniqueIDs: [recID])
			let delCalls = try await mgr.deleteRecentCalls(uniqueIDs: [call.uniqueID])
			try await mgr.markMessagesAsRead(with: [recID])
			try await mgr.saveToPhotoLibrary([recID])
			let delAll = try await mgr.deleteAllRecentCalls()
			try await mgr.markRecentCallsAsRead()
			expect(sawBatch && sawFetch && versionMatches && delCalls == 0 && delAll == 0,
				"HistoryCoalescingManager stream version/events and async ops succeed")
		} catch {
			expect(false, "HistoryCoalescingManager unexpected error: \(error)")
		}

		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		fflush(nil)
		exit(failures == 0 ? 0 : 1)
	}
}
