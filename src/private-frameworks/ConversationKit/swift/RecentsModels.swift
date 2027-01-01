// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Recents call-item models, metadata, constants, and ObjC extensions of
// ConversationKit.framework. Names and signatures come from application import
// records; enum widths, constants, and initializer defaults are GUESS.

import Contacts
import ConversationKitShims
import FaceTimeMessageStore
import Foundation
import SwiftUI
import UIKit

public struct ConversationLink {
	public init() {}
}

public struct RecentOngoingConversationMetadata {
	public init() {}
}

public enum RecentsCallHandleType: Equatable, Hashable {
	case phoneNumber
	case emailAddress
	case generic
	case unknown
}

public struct RecentsCallHandle: Equatable, Hashable {
	public let type: RecentsCallHandleType
	public let value: String?

	public init(type: RecentsCallHandleType, value: String?) {
		self.type = type
		self.value = value
	}
}

public struct RecentCallRecentItemMetadata {
	public let uniqueId: String
	public let date: Date?
	public let recentCall: CHRecentCall?
	public let mediaType: CHRecentCallMediaType?
	public let remoteParticipantHandles: Set<RecentsCallHandle>?
	public let countOfExcludedHandles: Int
	public let groupUUID: UUID?
	public let conversationLink: ConversationLink?
	public let conversationID: UUID?
	public let messageIndicatorViewModel: TPMessageIndicatorViewModel?

	public init(
		uniqueId: String,
		date: Date?,
		recentCall: CHRecentCall?,
		mediaType: CHRecentCallMediaType?,
		remoteParticipantHandles: Set<RecentsCallHandle>?,
		countOfExcludedHandles: Int,
		groupUUID: UUID?,
		conversationLink: ConversationLink?,
		conversationID: UUID?
	) {
		self.uniqueId = uniqueId
		self.date = date
		self.recentCall = recentCall
		self.mediaType = mediaType
		self.remoteParticipantHandles = remoteParticipantHandles
		self.countOfExcludedHandles = countOfExcludedHandles
		self.groupUUID = groupUUID
		self.conversationLink = conversationLink
		self.conversationID = conversationID
		self.messageIndicatorViewModel = nil
	}
}

public enum RecentsCallItemType {
	case audioMessage(RecentCallRecentItemMetadata)
	case videoMessage(RecentCallRecentItemMetadata)
	case link(ConversationLink)
	case recent(RecentCallRecentItemMetadata)
	case ongoing(RecentOngoingConversationMetadata)
}

public struct ParticipantList {
	public let handles: [TUHandle]
	public init(handles: [TUHandle]) { self.handles = handles }
}

public struct RecentsCallItem {
	public let callUniqueId: String?
	public let date: Date?
	public let title: String?
	public let type: RecentsCallItemType
	public let tuHandles: Set<TUHandle>
	public let handleForMailCallback: TUHandle?
	public let messageIndicatorViewModel: TPMessageIndicatorViewModel?
	public var contactHasUnreadAudioMessages: Bool = false
	public var contactHasUnreadVideoMessages: Bool = false

	public var isRecentCall: Bool {
		if case .recent = type { return true }
		return false
	}

	public var isAudioMessage: Bool {
		if case .audioMessage = type { return true }
		return false
	}

	public var isVideoMessage: Bool {
		if case .videoMessage = type { return true }
		return false
	}

	public var hasAudioMessage: Bool { isAudioMessage || contactHasUnreadAudioMessages }
	public var hasVideoMessage: Bool { isVideoMessage || contactHasUnreadVideoMessages }

	public init?(recentItem: RecentsCallItem, messageItem: RecentsCallItem, faceTimeHandles: [String]) {
		_ = faceTimeHandles
		self.callUniqueId = recentItem.callUniqueId ?? messageItem.callUniqueId
		self.date = recentItem.date ?? messageItem.date
		self.title = recentItem.title ?? messageItem.title
		self.type = recentItem.type
		self.tuHandles = recentItem.tuHandles.union(messageItem.tuHandles)
		self.handleForMailCallback = recentItem.handleForMailCallback ?? messageItem.handleForMailCallback
		self.messageIndicatorViewModel = messageItem.messageIndicatorViewModel ?? recentItem.messageIndicatorViewModel
		self.contactHasUnreadAudioMessages = recentItem.contactHasUnreadAudioMessages || messageItem.hasAudioMessage
		self.contactHasUnreadVideoMessages = recentItem.contactHasUnreadVideoMessages || messageItem.hasVideoMessage
	}

	public init?(
		recentsCallMetadata: RecentCallRecentItemMetadata,
		contacts: [CNContact],
		title: String?,
		subtitle: String?,
		forcedSubtitle: String?,
		senderIdentity: String?,
		occurrenceCount: String?,
		applicationIcon: UIImage?,
		type: RecentsCallItemType?,
		isCommTrustBlocked: Bool,
		faceTimeHandles: [String]
	) {
		_ = (contacts, subtitle, forcedSubtitle, senderIdentity, occurrenceCount, applicationIcon, isCommTrustBlocked, faceTimeHandles)
		self.callUniqueId = recentsCallMetadata.uniqueId
		self.date = recentsCallMetadata.date
		self.title = title
		self.type = type ?? .recent(recentsCallMetadata)
		self.tuHandles = []
		self.handleForMailCallback = nil
		self.messageIndicatorViewModel = recentsCallMetadata.messageIndicatorViewModel
	}

	public init(
		message: FaceTimeMessageStore.Message,
		title: String,
		contact: CNContact?,
		messageType: FaceTimeMessageStore.MessageType
	) {
		_ = (message, contact)
		let meta = RecentCallRecentItemMetadata(
			uniqueId: "", date: nil, recentCall: nil, mediaType: nil,
			remoteParticipantHandles: nil, countOfExcludedHandles: 0,
			groupUUID: nil, conversationLink: nil, conversationID: nil
		)
		self.callUniqueId = nil
		self.date = nil
		self.title = title
		self.type = messageType == .video ? .videoMessage(meta) : .audioMessage(meta)
		self.tuHandles = []
		self.handleForMailCallback = nil
		self.messageIndicatorViewModel = nil
	}
}

public struct LinkDetailHeader {
	public let title: SwiftUI.Binding<String?>
	public let invitedMemberHandles: SwiftUI.Binding<Set<TUHandle>?>
	public let badgeImage: UIImage?

	public init(
		title: SwiftUI.Binding<String?>,
		invitedMemberHandles: SwiftUI.Binding<Set<TUHandle>?>,
		badgeImage: UIImage?
	) {
		self.title = title
		self.invitedMemberHandles = invitedMemberHandles
		self.badgeImage = badgeImage
	}
}

public enum DetailsViewPopoverConstants {
	// GUESS: layout constants not yet measured on macOS 26.
	public static var edgeInsets: SwiftUI.EdgeInsets { SwiftUI.EdgeInsets(top: 16, leading: 16, bottom: 16, trailing: 16) }
	public static var popoverWidth: Double { 320 }
}

extension CHRecentCall: SpamModelable {}

extension CNMutableContact {
	public convenience init(handle: TUHandle) {
		self.init()
		guard let value = handle.value, !value.isEmpty else {
			return
		}
		// GUESS: type 3 is an e-mail address and 2 a phone number (as in CXHandle); a generic handle is told
		// apart by the "@". Neither gets a label.
		if handle.type == 3 || (handle.type != 2 && value.contains("@")) {
			emailAddresses = [CNLabeledValue(label: nil, value: value as NSString)]
		} else if let number = CNPhoneNumber(stringValue: value) {
			phoneNumbers = [CNLabeledValue(label: nil, value: number)]
		}
	}
}

extension TUVideoDeviceController {
	public func updateCurrentVideoOrientation(_ orientation: CNKDeviceOrientation) {
		_ = orientation
		NSLog("STUB: ConversationKit.TUVideoDeviceController.updateCurrentVideoOrientation does nothing")
	}
}
