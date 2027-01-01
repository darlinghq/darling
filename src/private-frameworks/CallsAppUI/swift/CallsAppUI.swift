// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CallsAppServices
import CallsAppServicesShims
import FaceTimeMessageStore
import Foundation
import UIKit

/// Only the case that applications import; the others are not known.
public enum AppType {
	case FaceTime
}

// GUESS: no requirement is known.
public protocol LegacyMailboxServiceProtocol {}

/// Makes the views with the details of a call.
public protocol RecentsDetailProvider {
	func contactDetailViewController(for item: RecentsItem) async -> UIViewController?
	func voicemailDetailViewController(for item: RecentsItem, deleteAction: @escaping @Sendable () async -> (),
		callbackAction: @escaping @Sendable () -> ()) async -> UIViewController?
	func voicemailDetailViewController(for item: RecentsItem, appType: AppType, deleteAction: @escaping @Sendable () async -> (),
		callbackAction: @escaping @Sendable () -> ()) async -> UIViewController?
	func detailViewController(for message: Message) async -> UIViewController?
	func detailViewController(for call: CHRecentCall) async -> UIViewController?
}

extension RecentsDetailProvider {
	public func contactDetailViewController(for item: RecentsItem) async -> UIViewController? { nil }
	public func voicemailDetailViewController(for item: RecentsItem, deleteAction: @escaping @Sendable () async -> (),
		callbackAction: @escaping @Sendable () -> ()) async -> UIViewController? { nil }
	public func voicemailDetailViewController(for item: RecentsItem, appType: AppType, deleteAction: @escaping @Sendable () async -> (),
		callbackAction: @escaping @Sendable () -> ()) async -> UIViewController? { nil }
}

private final class RecentsTableAdapter: NSObject, UITableViewDataSource {
	func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
		0
	}

	func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
		tableView.dequeueReusableCell(withIdentifier: "CallsRecentsCell")
			?? UITableViewCell(style: .subtitle, reuseIdentifier: "CallsRecentsCell")
	}
}

/// The main recents list of Phone. Darling keeps no history of calls yet, so it displays
/// a clean-room header, filter control, empty table, and empty-state placeholder.
// GUESS: UIViewController superclass (macOS uses a private intermediate superclass) and Darling's own empty-list UI.
public class RecentsViewController: UIViewController {
	let recentsDataSource: RecentsItemDataSource
	private var tableAdapter: RecentsTableAdapter?
	private var filterControl: UISegmentedControl?
	private var tableView: UITableView?
	private var emptyHeadingLabel: UILabel?
	private var emptyDetailLabel: UILabel?

	public init(recentsDetailProvider: (any RecentsDetailProvider)?, recentsDataSource: RecentsItemDataSource,
		recentsRemindersDataSource: RecentsItemDataSource?, favoritesDataSource: FavoritesDataSource?,
		legacyMailboxService: (any LegacyMailboxServiceProtocol)?,
		keypadViewController: (viewController: UIViewController, buttonsReload: @MainActor () -> ())?) {
		_ = (recentsDetailProvider, recentsRemindersDataSource, favoritesDataSource, legacyMailboxService, keypadViewController)
		self.recentsDataSource = recentsDataSource
		super.init(nibName: nil, bundle: nil)
		self.title = "Recents"
	}

	public required init?(coder: NSCoder) { nil }

	override public func viewDidLoad() {
		super.viewDidLoad()
		view.backgroundColor = .secondarySystemBackground

		let headerLabel = UILabel()
		headerLabel.text = "Recents"
		headerLabel.font = UIFont.boldSystemFont(ofSize: 22)
		headerLabel.textColor = .label
		headerLabel.translatesAutoresizingMaskIntoConstraints = false
		view.addSubview(headerLabel)

		let filter = UISegmentedControl(items: ["All", "Missed"])
		filter.selectedSegmentIndex = 0
		filter.translatesAutoresizingMaskIntoConstraints = false
		filter.addTarget(self, action: #selector(filterChanged(_:)), for: .valueChanged)
		view.addSubview(filter)
		filterControl = filter

		let adapter = RecentsTableAdapter()
		tableAdapter = adapter
		let table = UITableView(frame: .zero, style: .plain)
		table.backgroundColor = .clear
		table.translatesAutoresizingMaskIntoConstraints = false
		table.dataSource = adapter
		view.addSubview(table)
		tableView = table

		let heading = UILabel()
		heading.font = UIFont.boldSystemFont(ofSize: 18)
		heading.textColor = .label
		heading.textAlignment = .center
		heading.translatesAutoresizingMaskIntoConstraints = false
		emptyHeadingLabel = heading

		let detail = UILabel()
		detail.font = UIFont.systemFont(ofSize: 13)
		detail.textColor = .secondaryLabel
		detail.textAlignment = .center
		detail.numberOfLines = 0
		detail.translatesAutoresizingMaskIntoConstraints = false
		emptyDetailLabel = detail

		let emptyStack = UIStackView(arrangedSubviews: [heading, detail])
		emptyStack.axis = .vertical
		emptyStack.alignment = .center
		emptyStack.spacing = 6
		emptyStack.isUserInteractionEnabled = false
		emptyStack.translatesAutoresizingMaskIntoConstraints = false
		view.addSubview(emptyStack)

		let safe = view.safeAreaLayoutGuide
		let headerTrailing: NSLayoutConstraint = headerLabel.trailingAnchor.constraint(equalTo: safe.trailingAnchor, constant: -16)
		let filterTrailing: NSLayoutConstraint = filter.trailingAnchor.constraint(equalTo: safe.trailingAnchor, constant: -16)
		let emptyLeading: NSLayoutConstraint = emptyStack.leadingAnchor.constraint(greaterThanOrEqualTo: safe.leadingAnchor, constant: 20)
		let emptyTrailing: NSLayoutConstraint = emptyStack.trailingAnchor.constraint(lessThanOrEqualTo: safe.trailingAnchor, constant: -20)
		let emptyTop: NSLayoutConstraint = emptyStack.topAnchor.constraint(greaterThanOrEqualTo: table.topAnchor, constant: 8)
		let emptyBottom: NSLayoutConstraint = emptyStack.bottomAnchor.constraint(lessThanOrEqualTo: table.bottomAnchor, constant: -8)
		let emptyCenterY: NSLayoutConstraint = emptyStack.centerYAnchor.constraint(equalTo: table.centerYAnchor)
		headerTrailing.priority = NSLayoutConstraint.Priority(999)
		filterTrailing.priority = NSLayoutConstraint.Priority(999)
		emptyLeading.priority = NSLayoutConstraint.Priority(999)
		emptyTrailing.priority = NSLayoutConstraint.Priority(998)
		emptyTop.priority = NSLayoutConstraint.Priority(999)
		emptyBottom.priority = NSLayoutConstraint.Priority(998)
		emptyCenterY.priority = NSLayoutConstraint.Priority(900)

		NSLayoutConstraint.activate([
			headerLabel.topAnchor.constraint(equalTo: safe.topAnchor, constant: 16),
			headerLabel.leadingAnchor.constraint(equalTo: safe.leadingAnchor, constant: 16),
			headerTrailing,

			filter.topAnchor.constraint(equalTo: headerLabel.bottomAnchor, constant: 10),
			filter.leadingAnchor.constraint(equalTo: safe.leadingAnchor, constant: 16),
			filterTrailing,

			table.topAnchor.constraint(equalTo: filter.bottomAnchor, constant: 8),
			table.leadingAnchor.constraint(equalTo: view.leadingAnchor),
			table.trailingAnchor.constraint(equalTo: view.trailingAnchor),
			table.bottomAnchor.constraint(equalTo: view.bottomAnchor),

			emptyStack.centerXAnchor.constraint(equalTo: table.centerXAnchor),
			emptyCenterY,
			emptyLeading,
			emptyTrailing,
			emptyTop,
			emptyBottom,
		])

		updateEmptyState()
	}

	@objc private func filterChanged(_ sender: UISegmentedControl) {
		_ = sender
		updateEmptyState()
		tableView?.reloadData()
	}

	private func updateEmptyState() {
		if filterControl?.selectedSegmentIndex == 1 {
			emptyHeadingLabel?.text = "No Missed Calls"
			emptyDetailLabel?.text = "Missed calls will appear here."
		} else {
			emptyHeadingLabel?.text = "No Recents"
			emptyDetailLabel?.text = "Recent calls will appear here."
		}
	}

	public final func presentVoicemailDetails(uuid: UUID) async {
		_ = uuid
		NSLog("STUB: CallsAppUI.RecentsViewController has no voicemail to present")
	}
}

public class VoicemailDetailViewController: UIViewController {
	public init(item: RecentsItem, appType: AppType, deleteAction: @escaping () async -> (), callbackAction: @escaping () -> (),
		contactDetailViewController: @escaping (CNContact) -> UIViewController?) {
		super.init(nibName: nil, bundle: nil)
		NSLog("STUB: CallsAppUI.VoicemailDetailViewController is empty")
	}

	public required init?(coder: NSCoder) { nil }
}
