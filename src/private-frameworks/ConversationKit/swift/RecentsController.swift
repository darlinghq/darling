// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Recents protocols and RecentsListViewController of ConversationKit.framework.
// Names and signatures come from application import records; protocol
// class-bounds (16B vs 40B existential layout), delegate storage, and stub
// controller behavior are GUESS (not yet measured on macOS 26).

import Contacts
import ConversationKitShims
import FaceTimeMessageStore
import Foundation
import UIKit

// GUESS: class-bound so RecentCallProviding.delegate can be stored weakly.
public protocol WeaklyHoldable: AnyObject {}

// GUESS: non-class-bound protocol (existential layout not yet measured on macOS 26).
public protocol HistoryItemProtocol {
	var isRecentCall: Bool { get }
	var isAudioMessage: Bool { get }
	var isVideoMessage: Bool { get }
	var isJunk: Bool { get }
	var isRead: Bool { get }
	var isMissed: Bool { get }
	var isMessage: Bool { get }
}

// GUESS: non-class-bound protocol (paired with WeaklyHoldable where weak storage is needed).
public protocol RecentCallProviderDelegate {
	func recentCallsDidChange()
	func acceptedIntroductionsDidChange()
}

// GUESS: non-class-bound protocol (existential layout not yet measured on macOS 26).
public protocol RecentCallProviding {
	var delegate: (any RecentCallProviderDelegate & WeaklyHoldable)? { get set }
	var presentScreenTimeShield: (@Sendable (any TUFilteredRequest) -> Void)? { get set }
	func contactsForConversation(_ conversation: TUConversation) -> [CNContact]
	func deleteVideoMessageCallItems(_ items: [RecentsCallItem]) async throws
	func markRecentCallsAsRead()
	func markCallItemAsRead(_ items: [RecentsCallItem]) async throws
	func deleteRecentCalls(_ items: [RecentsCallItem])
	func performCallRequest(forRecentsCallItem item: RecentsCallItem)
	func performCallRequest(forHandles handles: Set<TUHandle>, otherInvitedHandles: Set<TUHandle>, isAudio: Bool)
	func deleteAllRecentCalls()
	func saveToPhotoLibrary(_ uniqueIDs: [UUID]) async throws
	func deleteAllItemsForContacts(_ items: [RecentsCallItem]) async throws
}

// GUESS: non-class-bound protocol (existential layout not yet measured on macOS 26).
public protocol RecentsControllable {
	func recentCallItems(faceTimeHandles: [String]) -> [RecentsCallItem]?
	var recentCallsCount: Int { get }
	var hasFinishedInitialFetch: Bool { get }
	func prePopulateContactsCache()
	var recentFaceTimeCallsCount: Int { get }
	var didChangeNotificationName: NSNotification.Name? { get }
	func callItems(
		for queries: [(predicate: (any HistoryItemProtocol) -> Bool, requireMostRecentItemMatch: Bool)],
		faceTimeHandles: [String]
	) -> [[RecentsCallItem]]
}

extension RecentsControllable {
	// GUESS: default 0 for empty history.
	public var recentCallsCount: Int { 0 }
}

// GUESS: non-class-bound protocol (existential layout not yet measured on macOS 26).
public protocol RecentCallDetailControllerFactoryProtocol {
	func makeContactDetailController(forContact contact: CNContact) -> UIViewController
	func makeUnknownContactDetailController(forContact contact: CNContact) -> UIViewController
	func makeRecentCallDetailController(
		forRecentsCallItem item: RecentsCallItem,
		customInfoButtonAction: ((CNContact?, UIView, CGRect) -> Void)?
	) -> UIViewController?
	func makeDetailControllerForRecentCall(
		_ recentCall: CHRecentCall,
		recentCallTitle: String?,
		customInfoButtonAction: ((CNContact?, UIView, CGRect) -> Void)?
	) -> UIViewController?
}

// GUESS: non-class-bound protocol (existential layout not yet measured on macOS 26).
public protocol RecentsListViewControllerMacCatalystDelegate {
	func recentsListViewController(
		_ controller: RecentsListViewController,
		didRequestUnknownContactPopoverForRecentsCallItem item: RecentsCallItem,
		customSourceView: UIView?,
		sourceRect: CGRect
	)
	func recentsListViewController(
		_ controller: RecentsListViewController,
		didRequestUnknownContactPopoverForHandle handle: TUHandle,
		customSourceView: UIView?,
		sourceRect: CGRect
	)
}

private final class RecentsCollectionAdapter: NSObject, UICollectionViewDataSource, UICollectionViewDelegate {
	static let cellReuseIdentifier = "CNKRecentsCallCell"

	func collectionView(_ collectionView: UICollectionView, numberOfItemsInSection section: Int) -> Int {
		0
	}

	func collectionView(_ collectionView: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
		collectionView.dequeueReusableCell(withReuseIdentifier: Self.cellReuseIdentifier, for: indexPath)
	}
}

open class RecentsListViewController: UIViewController {
	// GUESS: non-class-bound protocol (existential layout not yet measured on macOS 26).
	public protocol VoicemailDetailBuilding {
		func createVoicemailDetailViewController(
			message: FaceTimeMessageStore.Message,
			deleteAction: @escaping () -> Void,
			callbackAction: @escaping () -> Void,
			showDetail: @escaping () -> Void
		) -> UIViewController?
	}

	open var collectionView: UICollectionView
	open var touchBarController: (any DFRControllerProtocol)?
	open var contactPreview: ((String, URL, CGRect) -> Void)?
	// GUESS: strong storage because RecentsListViewControllerMacCatalystDelegate is non-class-bound here.
	open var macCatalystDelegate: (any RecentsListViewControllerMacCatalystDelegate)?
	open var voicemailDetailBuilder: (any VoicemailDetailBuilding)?
	open var presentScreenTimeShield: ((any TUFilteredRequest) -> Void)?
	open var setPreventsApplicationTerminationWhenModal: (String) -> Void = { _ in }

	private var collectionAdapter: RecentsCollectionAdapter?
	private var emptyStateView: UIStackView?

	public init(
		recentCallProvider: any RecentCallProviding & RecentsControllable,
		detailControllerFactory: (any RecentCallDetailControllerFactoryProtocol)?,
		contactStore: CNContactStore?
	) {
		// Do not dispatch through recentCallProvider: its protocol witness table layout is unmeasured on macOS 26.
		let layout = UICollectionViewFlowLayout()
		layout.scrollDirection = .vertical
		layout.minimumLineSpacing = 4
		layout.sectionInset = UIEdgeInsets(top: 8, left: 12, bottom: 8, right: 12)
		layout.itemSize = CGSize(width: 280, height: 52)
		self.collectionView = UICollectionView(frame: .zero, collectionViewLayout: layout)
		super.init(nibName: nil, bundle: nil)
		self.title = "Recents"
	}

	@available(*, unavailable)
	public required init?(coder: NSCoder) {
		fatalError("init(coder:) is not implemented")
	}

	override open func viewDidLoad() {
		super.viewDidLoad()
		view.backgroundColor = .secondarySystemBackground

		let adapter = collectionAdapter ?? RecentsCollectionAdapter()
		collectionAdapter = adapter
		collectionView.frame = view.bounds
		collectionView.autoresizingMask = [.flexibleWidth, .flexibleHeight]
		collectionView.backgroundColor = .clear
		collectionView.register(UICollectionViewCell.self, forCellWithReuseIdentifier: RecentsCollectionAdapter.cellReuseIdentifier)
		collectionView.dataSource = adapter
		collectionView.delegate = adapter
		if collectionView.superview !== view {
			view.addSubview(collectionView)
		}

		guard emptyStateView?.superview !== view else { return }
		let heading = UILabel()
		heading.text = "No Recents"
		heading.font = UIFont.boldSystemFont(ofSize: 18)
		heading.textColor = .label
		heading.textAlignment = .center

		let detail = UILabel()
		detail.text = "Recent FaceTime calls will appear here."
		detail.font = UIFont.systemFont(ofSize: 13)
		detail.textColor = .secondaryLabel
		detail.textAlignment = .center
		detail.numberOfLines = 0

		let stack = UIStackView(arrangedSubviews: [heading, detail])
		stack.axis = .vertical
		stack.alignment = .center
		stack.spacing = 6
		stack.isUserInteractionEnabled = false
		stack.translatesAutoresizingMaskIntoConstraints = false
		view.addSubview(stack)
		emptyStateView = stack

		let safe = view.safeAreaLayoutGuide
		let emptyLeading: NSLayoutConstraint = stack.leadingAnchor.constraint(greaterThanOrEqualTo: safe.leadingAnchor, constant: 20)
		let emptyTrailing: NSLayoutConstraint = stack.trailingAnchor.constraint(lessThanOrEqualTo: safe.trailingAnchor, constant: -20)
		let emptyTop: NSLayoutConstraint = stack.topAnchor.constraint(greaterThanOrEqualTo: safe.topAnchor, constant: 8)
		let emptyBottom: NSLayoutConstraint = stack.bottomAnchor.constraint(lessThanOrEqualTo: safe.bottomAnchor, constant: -8)
		let emptyCenterY: NSLayoutConstraint = stack.centerYAnchor.constraint(equalTo: safe.centerYAnchor)
		emptyLeading.priority = NSLayoutConstraint.Priority(999)
		emptyTrailing.priority = NSLayoutConstraint.Priority(998)
		emptyTop.priority = NSLayoutConstraint.Priority(999)
		emptyBottom.priority = NSLayoutConstraint.Priority(998)
		emptyCenterY.priority = NSLayoutConstraint.Priority(900)
		NSLayoutConstraint.activate([
			stack.centerXAnchor.constraint(equalTo: safe.centerXAnchor),
			emptyCenterY,
			emptyLeading,
			emptyTrailing,
			emptyTop,
			emptyBottom,
		])
	}

	override open func viewDidLayoutSubviews() {
		super.viewDidLayoutSubviews()
		guard let layout = collectionView.collectionViewLayout as? UICollectionViewFlowLayout,
			layout.scrollDirection == .vertical,
			collectionView.bounds.width > 0
		else { return }
		let insets = collectionView.adjustedContentInset
		let available = collectionView.bounds.width - insets.left - insets.right
			- layout.sectionInset.left - layout.sectionInset.right
		let width = max(1, available)
		if layout.itemSize.width != width {
			layout.itemSize = CGSize(width: width, height: 52)
		}
	}
}

extension RecentsListViewController {
	public func presentDetailsView(for recentCall: CHRecentCall) {
		_ = recentCall
		NSLog("STUB: ConversationKit.RecentsListViewController.presentDetailsView does nothing")
	}

	public func showLinkDetailViewController(for link: String) {
		_ = link
		NSLog("STUB: ConversationKit.RecentsListViewController.showLinkDetailViewController does nothing")
	}

	public func showVideoPlayerForMessage(withUUID uuid: UUID, bypassSafety: Bool) {
		_ = (uuid, bypassSafety)
		NSLog("STUB: ConversationKit.RecentsListViewController.showVideoPlayerForMessage does nothing")
	}
}
