// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Recents list, metadata, protocols, and extensions of ConversationKit.framework
// (unmeasured on macOS 26; verifies ABI exports, conformance, and round-trips).

import Contacts
import ConversationKit
import ConversationKitShims
import FaceTimeMessageStore
import Foundation
import SwiftUI
import UIKit

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

private final class DummyDelegate: RecentCallProviderDelegate, WeaklyHoldable {
	var recentChanges = 0
	var introChanges = 0
	func recentCallsDidChange() { recentChanges += 1 }
	func acceptedIntroductionsDidChange() { introChanges += 1 }
}

private struct DummyHistoryItem: HistoryItemProtocol {
	var isRecentCall: Bool = true
	var isAudioMessage: Bool = false
	var isVideoMessage: Bool = false
	var isJunk: Bool = false
	var isRead: Bool = true
	var isMissed: Bool = false
	var isMessage: Bool = false
}

private final class DummyDetailFactory: RecentCallDetailControllerFactoryProtocol {
	var calls = 0
	func makeContactDetailController(forContact contact: CNContact) -> UIViewController {
		_ = contact; calls += 1; return UIViewController()
	}
	func makeUnknownContactDetailController(forContact contact: CNContact) -> UIViewController {
		_ = contact; calls += 1; return UIViewController()
	}
	func makeRecentCallDetailController(
		forRecentsCallItem item: RecentsCallItem,
		customInfoButtonAction: ((CNContact?, UIView, CGRect) -> Void)?
	) -> UIViewController? {
		_ = (item, customInfoButtonAction); calls += 1; return UIViewController()
	}
	func makeDetailControllerForRecentCall(
		_ recentCall: CHRecentCall, recentCallTitle: String?,
		customInfoButtonAction: ((CNContact?, UIView, CGRect) -> Void)?
	) -> UIViewController? {
		_ = (recentCall, recentCallTitle, customInfoButtonAction); calls += 1; return UIViewController()
	}
}

private final class DummyCatalystDelegate: RecentsListViewControllerMacCatalystDelegate {
	var itemRequests = 0
	var handleRequests = 0
	func recentsListViewController(
		_ controller: RecentsListViewController,
		didRequestUnknownContactPopoverForRecentsCallItem item: RecentsCallItem,
		customSourceView: UIView?, sourceRect: CGRect
	) { _ = (controller, item, customSourceView, sourceRect); itemRequests += 1 }
	func recentsListViewController(
		_ controller: RecentsListViewController,
		didRequestUnknownContactPopoverForHandle handle: TUHandle,
		customSourceView: UIView?, sourceRect: CGRect
	) { _ = (controller, handle, customSourceView, sourceRect); handleRequests += 1 }
}

private final class DummyVoicemailBuilder: RecentsListViewController.VoicemailDetailBuilding {
	var created = 0
	func createVoicemailDetailViewController(
		message: FaceTimeMessageStore.Message, deleteAction: @escaping () -> Void,
		callbackAction: @escaping () -> Void, showDetail: @escaping () -> Void
	) -> UIViewController? {
		_ = message; deleteAction(); callbackAction(); showDetail(); created += 1; return UIViewController()
	}
}

private final class DummyProvider: RecentCallProviding, RecentsControllable {
	var failOnDispatch = false
	weak var delegateStorage: (any RecentCallProviderDelegate & WeaklyHoldable)?
	var delegate: (any RecentCallProviderDelegate & WeaklyHoldable)? {
		get { if failOnDispatch { expect(false, "unexpected delegate read on unmeasured protocol") }; return delegateStorage }
		set { if failOnDispatch { expect(false, "unexpected delegate write on unmeasured protocol") }; delegateStorage = newValue }
	}
	var presentScreenTimeShield: (@Sendable (any TUFilteredRequest) -> Void)?
	func contactsForConversation(_ conversation: TUConversation) -> [CNContact] { [] }
	func deleteVideoMessageCallItems(_ items: [RecentsCallItem]) async throws {}
	func markRecentCallsAsRead() {}
	func markCallItemAsRead(_ items: [RecentsCallItem]) async throws {}
	func deleteRecentCalls(_ items: [RecentsCallItem]) {}
	func performCallRequest(forRecentsCallItem item: RecentsCallItem) {}
	func performCallRequest(forHandles handles: Set<TUHandle>, otherInvitedHandles: Set<TUHandle>, isAudio: Bool) {}
	func deleteAllRecentCalls() {}
	func saveToPhotoLibrary(_ uniqueIDs: [UUID]) async throws {}
	func deleteAllItemsForContacts(_ items: [RecentsCallItem]) async throws {}
	func recentCallItems(faceTimeHandles: [String]) -> [RecentsCallItem]? {
		if failOnDispatch { expect(false, "unexpected recentCallItems dispatch on unmeasured protocol") }
		return []
	}
	var hasFinishedInitialFetch: Bool {
		if failOnDispatch { expect(false, "unexpected hasFinishedInitialFetch dispatch on unmeasured protocol") }
		return true
	}
	func prePopulateContactsCache() {
		if failOnDispatch { expect(false, "unexpected prePopulateContactsCache dispatch on unmeasured protocol") }
	}
	var recentFaceTimeCallsCount: Int { 0 }
	var didChangeNotificationName: NSNotification.Name? {
		if failOnDispatch { expect(false, "unexpected didChangeNotificationName dispatch on unmeasured protocol") }
		return nil
	}
	func callItems(
		for queries: [(predicate: (any HistoryItemProtocol) -> Bool, requireMostRecentItemMatch: Bool)],
		faceTimeHandles: [String]
	) -> [[RecentsCallItem]] { queries.map { _ in [] } }
}

@main struct Test {
	static func main() {
		let h1 = RecentsCallHandle(type: .phoneNumber, value: "+15555550100")
		let h2 = RecentsCallHandle(type: .phoneNumber, value: "+15555550100")
		let h3 = RecentsCallHandle(type: .emailAddress, value: "a@example.com")
		expect(h1 == h2 && h1 != h3 && Set([h1, h2, h3]).count == 2, "RecentsCallHandle Equatable/Hashable")
		expect(Set<RecentsCallHandleType>([.phoneNumber, .emailAddress, .generic, .unknown, .generic]).count == 4,
			"RecentsCallHandleType 4 distinct cases")

		let rawCall = CHRecentCall(), now = Date(timeIntervalSince1970: 1700000000)
		let groupID = UUID(), convID = UUID()
		let meta = RecentCallRecentItemMetadata(
			uniqueId: "call-1", date: now, recentCall: rawCall, mediaType: CHRecentCallMediaTypeVideo,
			remoteParticipantHandles: [h1], countOfExcludedHandles: 1, groupUUID: groupID,
			conversationLink: ConversationLink(), conversationID: convID
		)
		expect(meta.uniqueId == "call-1" && meta.date == now && meta.recentCall === rawCall
			&& meta.mediaType == CHRecentCallMediaTypeVideo && meta.remoteParticipantHandles == [h1]
			&& meta.countOfExcludedHandles == 1 && meta.groupUUID == groupID
			&& meta.conversationLink != nil && meta.conversationID == convID && meta.messageIndicatorViewModel == nil,
			"RecentCallRecentItemMetadata stores all 10 fields")

		let callItem = RecentsCallItem(
			recentsCallMetadata: meta, contacts: [CNContact()], title: "Alice", subtitle: "FaceTime",
			forcedSubtitle: nil, senderIdentity: nil, occurrenceCount: "2", applicationIcon: nil,
			type: nil, isCommTrustBlocked: false, faceTimeHandles: ["+15555550100"]
		)!
		let linkItem = RecentsCallItem(
			recentsCallMetadata: meta, contacts: [], title: nil, subtitle: nil, forcedSubtitle: nil,
			senderIdentity: nil, occurrenceCount: nil, applicationIcon: nil,
			type: .link(ConversationLink()), isCommTrustBlocked: false, faceTimeHandles: []
		)!
		let ongoingItem = RecentsCallItem(
			recentsCallMetadata: meta, contacts: [], title: nil, subtitle: nil, forcedSubtitle: nil,
			senderIdentity: nil, occurrenceCount: nil, applicationIcon: nil,
			type: .ongoing(RecentOngoingConversationMetadata()), isCommTrustBlocked: false, faceTimeHandles: []
		)!
		let msg = Message()
		let videoItem = RecentsCallItem(message: msg, title: "Bob", contact: nil, messageType: .video)
		var audioHolder = RecentsCallItem(message: msg, title: "Carol", contact: nil, messageType: .audio)
		audioHolder.contactHasUnreadVideoMessages = true
		let mergedAudio = RecentsCallItem(recentItem: linkItem, messageItem: audioHolder, faceTimeHandles: [])
		var mutableItem = callItem
		mutableItem.contactHasUnreadAudioMessages = true
		mutableItem.contactHasUnreadVideoMessages = true
		expect(callItem.isRecentCall && callItem.callUniqueId == "call-1" && callItem.title == "Alice"
			&& !linkItem.isRecentCall && !ongoingItem.isRecentCall && !callItem.isAudioMessage && !callItem.isVideoMessage
			&& videoItem.isVideoMessage && videoItem.hasVideoMessage && audioHolder.isAudioMessage
			&& mergedAudio?.title == "Carol" && mergedAudio?.hasAudioMessage == true && mergedAudio?.hasVideoMessage == true
			&& mutableItem.hasAudioMessage && mutableItem.hasVideoMessage,
			"RecentsCallItem initializers, .link/.ongoing types, merge propagation, and unread setters")

		let handleObj = TUHandle()
		let plist = ParticipantList(handles: [handleObj])
		expect(plist.handles.count == 1 && plist.handles[0] === handleObj, "ParticipantList stores handles")

		var titleVal: String? = "Link"
		var handlesVal: Set<TUHandle>? = [handleObj]
		let header = LinkDetailHeader(
			title: Binding(get: { titleVal }, set: { titleVal = $0 }),
			invitedMemberHandles: Binding(get: { handlesVal }, set: { handlesVal = $0 }),
			badgeImage: nil
		)
		expect(header.title.wrappedValue == "Link" && header.invitedMemberHandles.wrappedValue?.count == 1,
			"LinkDetailHeader stores bindings")

		let provider = DummyProvider()
		var recentHits = 0, introHits = 0
		autoreleasepool {
			let delegate = DummyDelegate()
			provider.delegate = delegate
			provider.delegate?.recentCallsDidChange()
			provider.delegate?.acceptedIntroductionsDidChange()
			recentHits = delegate.recentChanges
			introHits = delegate.introChanges
		}
		expect(provider.recentCallsCount == 0 && recentHits == 1 && introHits == 1 && provider.delegate == nil,
			"WeaklyHoldable weak delegate deallocates and RecentsControllable default recentCallsCount is 0")
		let qRes = provider.callItems(for: [(predicate: { $0.isRecentCall }, requireMostRecentItemMatch: true)], faceTimeHandles: [])
		expect(qRes.count == 1 && DummyHistoryItem().isRecentCall, "HistoryItemProtocol and callItems query")

		let factory = DummyDetailFactory()
		let catDelegate = DummyCatalystDelegate()
		let vmBuilder = DummyVoicemailBuilder()
		provider.failOnDispatch = true
		let vc = RecentsListViewController(recentCallProvider: provider, detailControllerFactory: factory, contactStore: nil)
		vc.touchBarController = nil
		vc.contactPreview = nil
		vc.macCatalystDelegate = catDelegate
		vc.voicemailDetailBuilder = vmBuilder
		vc.presentScreenTimeShield = nil
		var modalReason = "", actions = 0
		vc.setPreventsApplicationTerminationWhenModal = { modalReason = $0 }
		vc.setPreventsApplicationTerminationWhenModal("test")
		vc.presentDetailsView(for: rawCall)
		vc.showLinkDetailViewController(for: "https://example.com")
		vc.showVideoPlayerForMessage(withUUID: UUID(), bypassSafety: false)
		_ = factory.makeContactDetailController(forContact: CNContact())
		_ = factory.makeUnknownContactDetailController(forContact: CNContact())
		_ = factory.makeRecentCallDetailController(forRecentsCallItem: callItem, customInfoButtonAction: nil)
		_ = factory.makeDetailControllerForRecentCall(rawCall, recentCallTitle: "t", customInfoButtonAction: nil)
		vc.macCatalystDelegate?.recentsListViewController(vc, didRequestUnknownContactPopoverForRecentsCallItem: callItem, customSourceView: nil, sourceRect: .zero)
		vc.macCatalystDelegate?.recentsListViewController(vc, didRequestUnknownContactPopoverForHandle: handleObj, customSourceView: nil, sourceRect: .zero)
		_ = vc.voicemailDetailBuilder?.createVoicemailDetailViewController(
			message: msg, deleteAction: { actions += 1 }, callbackAction: { actions += 1 }, showDetail: { actions += 1 }
		)
		expect(modalReason == "test" && vc.collectionView.collectionViewLayout is UICollectionViewFlowLayout
			&& vc.title == "Recents"
			&& factory.calls == 4 && catDelegate.itemRequests == 1 && catDelegate.handleRequests == 1
			&& vmBuilder.created == 1 && actions == 3,
			"RecentsListViewController title, collectionView, delegates, factory, and voicemail builder")

		let env = ProcessInfo.processInfo.environment ?? [:]
		if !(env["DISPLAY"] ?? "").isEmpty || !(env["WAYLAND_DISPLAY"] ?? "").isEmpty {
			_ = vc.view
			vc.view.frame = CGRect(x: 0, y: 0, width: 320, height: 480)
			vc.view.layoutIfNeeded()
			vc.viewDidLayoutSubviews()
			expect(vc.collectionView.superview === vc.view, "RecentsListViewController attaches collectionView to view")
			expect(vc.collectionView.dataSource != nil && vc.collectionView.delegate != nil,
				"RecentsListViewController wires collectionView dataSource and delegate")
			let flow = vc.collectionView.collectionViewLayout as? UICollectionViewFlowLayout
			expect(flow?.itemSize.width == 296 && flow?.itemSize.height == 52,
				"viewDidLayoutSubviews sizes items to collectionView width minus sectionInset")
			expect(vc.collectionView.numberOfSections == 1 && vc.collectionView.numberOfItems(inSection: 0) == 0,
				"RecentsListViewController collectionView reports 1 section with 0 items")
			let emptyStack = vc.view.subviews.first { $0 is UIStackView } as? UIStackView
			let labels = emptyStack?.arrangedSubviews.compactMap { ($0 as? UILabel)?.text } ?? []
			expect(emptyStack != nil && emptyStack?.isHidden == false && emptyStack?.isUserInteractionEnabled == false
				&& labels == ["No Recents", "Recent FaceTime calls will appear here."],
				"RecentsListViewController shows non-blocking No Recents placeholder")
			let cvIdx = vc.view.subviews.firstIndex { $0 === vc.collectionView }
			let stackIdx = vc.view.subviews.firstIndex { $0 === emptyStack }
			expect(cvIdx != nil && stackIdx != nil && cvIdx! < stackIdx!, "Empty state stacks above collectionView")

			// Re-entering viewDidLoad must not duplicate the empty-state stack or reorder collectionView above it.
			vc.viewDidLoad()
			let stackCount = vc.view.subviews.filter { $0 is UIStackView }.count
			let cvIdx2 = vc.view.subviews.firstIndex { $0 === vc.collectionView }
			let stackIdx2 = vc.view.subviews.firstIndex { $0 === emptyStack }
			expect(stackCount == 1 && cvIdx2 != nil && stackIdx2 != nil && cvIdx2! < stackIdx2!,
				"viewDidLoad re-entry keeps single empty-state stack above collectionView")

			// Narrow width clamps itemSize.width to >= 1 without retaining stale wide width.
			vc.view.frame = CGRect(x: 0, y: 0, width: 10, height: 100)
			vc.view.layoutIfNeeded()
			vc.viewDidLayoutSubviews()
			expect(flow?.itemSize.width == 1 && flow?.itemSize.height == 52,
				"viewDidLayoutSubviews clamps narrow width to 1")
		} else {
			print("note: skipping UIKit view assertions (no DISPLAY or WAYLAND_DISPLAY)")
		}
		provider.failOnDispatch = false

		let insets = DetailsViewPopoverConstants.edgeInsets
		expect(DetailsViewPopoverConstants.popoverWidth == 320
			&& insets.top == 16 && insets.leading == 16 && insets.bottom == 16 && insets.trailing == 16,
			"DetailsViewPopoverConstants exact values")

		ReportSpamManager().reportFaceTimeCallSpam(call: rawCall)
		let contact = CNMutableContact(handle: handleObj)
		let mail = CNMutableContact(handle: TUHandle(type: 3, value: "someone@example.com"))
		let phone = CNMutableContact(handle: TUHandle(type: 2, value: "+1 555 0100"))
		expect(mail.emailAddresses.count == 1 && mail.emailAddresses[0].value as String == "someone@example.com"
				&& mail.phoneNumbers.isEmpty, "CNMutableContact(handle:) keeps an e-mail address")
		expect(phone.phoneNumbers.count == 1 && phone.phoneNumbers[0].value.stringValue == "+1 555 0100"
				&& phone.emailAddresses.isEmpty, "CNMutableContact(handle:) keeps a phone number")
		TUVideoDeviceController().updateCurrentVideoOrientation(CNKDeviceOrientationUnknown)
		expect(type(of: contact) === CNMutableContact.self,
			"CHRecentCall: SpamModelable, CNMutableContact(handle:), and TUVideoDeviceController extension")

		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		fflush(nil)
		exit(failures == 0 ? 0 : 1)
	}
}
