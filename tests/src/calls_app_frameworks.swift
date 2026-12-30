// Tests for FaceTimeMessageStore, CallsAppServices and CallsAppUI.

import CallsAppServices
import CallsAppServicesShims
import CallsAppUI
import CommunicationsUI
import Darwin
import FaceTimeMessageStore
import Foundation
import UIKit

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

@inline(never) func isUIViewControllerClass(_ cls: AnyClass) -> Bool { cls is UIViewController.Type }

@main struct Test {
	static func main() {
		setvbuf(stdout, nil, _IOLBF, 0)

		// FaceTimeMessageStore
		expect(MemoryLayout<MessageType>.size == 2 && MemoryLayout<MessageType>.alignment == 2, "MessageType is 2-byte align 2")
		expect(MemoryLayout<MailboxType>.size == 2 && MemoryLayout<MailboxType>.alignment == 2, "MailboxType is 2-byte align 2")
		expect(MemoryLayout<MessageStoreProvider>.size == 8 && MemoryLayout<MessageStoreProvider>.alignment == 8, "MessageStoreProvider is 8-byte align 8")
		expect(MemoryLayout<MessageStoreQuery>.size == 8 && MemoryLayout<MessageStoreQuery>.alignment == 8, "MessageStoreQuery is 8-byte align 8")
		expect(MessageType.audio.rawValue == 0 && MessageType.video.rawValue == 1, "MessageType rawValues work")
		let combined = MessageStoreQuery.types([.audio]) && MessageStoreQuery.mailbox([.inbox])
		if case .and(let items) = combined {
			expect(items.count == 2, "MessageStoreQuery && combines two queries")
		} else {
			expect(false, "MessageStoreQuery && returns .and")
		}

		// CallsAppServices & CallsAppUI
		let msg = Message()
		let _ = RecentsItem(message: msg, callProviderManager: nil)
		let convMgr = unsafeBitCast(NSObject(), to: TUConversationManager.self)
		let cfg = RecentsDataSourceConfiguration(
			conversationManager: convMgr,
			conversations: true,
			callHistoryUsingRecentsController: nil,
			linksAndSuggestions: false,
			messages: true,
			coalescingStrategy: .recents,
			showsThirdParty: false
		)
		let ds = RecentsItemDataSource(configuration: cfg, messageQuery: combined)
		ds.markRecentCallsAsRead(filterMode: .calls)
		expect(MemoryLayout<any LegacyMailboxServiceProtocol>.size == 40, "LegacyMailboxServiceProtocol existential is 40 bytes")
		expect(MemoryLayout<any RecentsDetailProvider>.size == 40, "RecentsDetailProvider existential is 40 bytes")
		expect(isUIViewControllerClass(RecentsViewController.self), "RecentsViewController is a UIViewController subclass")
		expect(isUIViewControllerClass(VoicemailDetailViewController.self), "VoicemailDetailViewController is a UIViewController subclass")

		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
