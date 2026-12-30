// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CallsAppServicesShims
import CommunicationsUI
import FaceTimeMessageStore
import Foundation

func stub(_ name: String) {
	NSLog("STUB: CallsAppServices.%@ does nothing", name)
}

// GUESS: no requirement is known.
public protocol RecentsControllable: AnyObject {}

/// One line of the list of recent calls.
public struct RecentsItem {
	let message: Message
	let callProviderManager: TUCallProviderManager?

	public init(message: Message, callProviderManager: TUCallProviderManager?) {
		self.message = message
		self.callProviderManager = callProviderManager
	}
}

public struct RecentsDataSourceConfiguration {
	/// Only the case that applications import; the others are not known.
	public enum CoalescingStrategy {
		case recents
	}

	let conversationManager: TUConversationManager
	let conversations: Bool
	let recentsController: (any RecentsControllable)?
	let linksAndSuggestions: Bool
	let messages: Bool
	let coalescingStrategy: CoalescingStrategy
	let showsThirdParty: Bool

	public init(conversationManager: TUConversationManager, conversations: Bool, callHistoryUsingRecentsController: (any RecentsControllable)?,
		linksAndSuggestions: Bool, messages: Bool, coalescingStrategy: CoalescingStrategy, showsThirdParty: Bool) {
		self.conversationManager = conversationManager
		self.conversations = conversations
		self.recentsController = callHistoryUsingRecentsController
		self.linksAndSuggestions = linksAndSuggestions
		self.messages = messages
		self.coalescingStrategy = coalescingStrategy
		self.showsThirdParty = showsThirdParty
	}
}

/// The recent calls. Darling keeps no history of calls, so there are none.
// GUESS: an empty list and no effect of marking calls as read; the favorites are never fetched.
public class RecentsItemDataSource: NSObject {
	let configuration: RecentsDataSourceConfiguration
	let messageQuery: MessageStoreQuery?

	public init(configuration: RecentsDataSourceConfiguration, messageQuery: MessageStoreQuery?) {
		self.configuration = configuration
		self.messageQuery = messageQuery
		super.init()
	}

	public final func markRecentCallsAsRead(filterMode: FilterMenuViewModel.Action) { stub("RecentsItemDataSource.markRecentCallsAsRead") }
}

public class FavoritesDataSource {
	let contactStore: CNContactStore

	public init(contactStore: CNContactStore) {
		self.contactStore = contactStore
	}

	public final func startInitialFetch() { stub("FavoritesDataSource.startInitialFetch") }
}
