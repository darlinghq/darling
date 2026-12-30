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

/// The main view of Phone. It is empty: Darling keeps no history of calls.
// GUESS: an empty view and no voicemail to present.
// GUESS: UIViewController superclass (macOS uses a private intermediate superclass).
public class RecentsViewController: UIViewController {
	let recentsDataSource: RecentsItemDataSource

	public init(recentsDetailProvider: (any RecentsDetailProvider)?, recentsDataSource: RecentsItemDataSource,
		recentsRemindersDataSource: RecentsItemDataSource?, favoritesDataSource: FavoritesDataSource?,
		legacyMailboxService: (any LegacyMailboxServiceProtocol)?,
		keypadViewController: (viewController: UIViewController, buttonsReload: @MainActor () -> ())?) {
		self.recentsDataSource = recentsDataSource
		super.init(nibName: nil, bundle: nil)
		NSLog("STUB: CallsAppUI.RecentsViewController shows no calls")
	}

	public required init?(coder: NSCoder) { nil }

	public final func presentVoicemailDetails(uuid: UUID) async {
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
