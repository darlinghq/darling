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

		let recentsVC = RecentsViewController(
			recentsDetailProvider: nil,
			recentsDataSource: ds,
			recentsRemindersDataSource: nil,
			favoritesDataSource: nil,
			legacyMailboxService: nil,
			keypadViewController: nil
		)
		expect(recentsVC.title == "Recents", "RecentsViewController sets title to Recents")
		let env = ProcessInfo.processInfo.environment ?? [:]
		if !(env["DISPLAY"] ?? "").isEmpty || !(env["WAYLAND_DISPLAY"] ?? "").isEmpty {
			_ = recentsVC.view
			recentsVC.view.frame = CGRect(x: 0, y: 0, width: 320, height: 670)
			recentsVC.view.layoutIfNeeded()
			let header = recentsVC.view.subviews.first { $0 is UILabel } as? UILabel
			let seg = recentsVC.view.subviews.first { $0 is UISegmentedControl } as? UISegmentedControl
			let table = recentsVC.view.subviews.first { $0 is UITableView } as? UITableView
			let stack = recentsVC.view.subviews.first { $0 is UIStackView } as? UIStackView
			expect(header?.text == "Recents", "RecentsViewController displays Recents header label")
			expect(seg != nil && seg?.numberOfSegments == 2 && seg?.selectedSegmentIndex == 0
				&& seg?.titleForSegment(at: 0) == "All" && seg?.titleForSegment(at: 1) == "Missed",
				"RecentsViewController displays All/Missed segmented control")
			expect(table != nil && table?.dataSource != nil && table?.numberOfSections == 1 && table?.numberOfRows(inSection: 0) == 0,
				"RecentsViewController displays empty UITableView with live dataSource")
			expect(stack?.isUserInteractionEnabled == false, "RecentsViewController empty state does not block table touches")
			let initialLabels = stack?.arrangedSubviews.compactMap { ($0 as? UILabel)?.text } ?? []
			expect(initialLabels == ["No Recents", "Recent calls will appear here."],
				"RecentsViewController shows No Recents placeholder for All filter")
			seg?.selectedSegmentIndex = 1
			seg?.sendActions(for: .valueChanged)
			let missedLabels = stack?.arrangedSubviews.compactMap { ($0 as? UILabel)?.text } ?? []
			expect(missedLabels == ["No Missed Calls", "Missed calls will appear here."],
				"RecentsViewController switches placeholder when Missed filter is selected")
			seg?.selectedSegmentIndex = 0
			seg?.sendActions(for: .valueChanged)
			let restoredLabels = stack?.arrangedSubviews.compactMap { ($0 as? UILabel)?.text } ?? []
			expect(restoredLabels == ["No Recents", "Recent calls will appear here."],
				"RecentsViewController restores No Recents placeholder when All filter is re-selected")
		} else {
			print("note: skipping UIKit view assertions (no DISPLAY or WAYLAND_DISPLAY)")
		}

		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
