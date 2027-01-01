// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import AppKit
import MailUIShims

// How the categories of the inbox look. Darling sorts no mail into categories, so there are no colors or pictures. All
// texts that a person can see are our own.

extension MUIBucket {
    public var localizedTitle: String { "Category \(rawValue)" }
    public var foregroundColor: NSColor? { nil }
    public var backgroundColor: NSColor? { nil }
    public var selectedImage: NSImage? { nil }
    public var unseenImage: NSImage? { nil }
}

extension MUICatchUpFeedbackType {
    public var title: String { "Feedback \(rawValue)" }
    public var image: NSImage? { nil }
}

/// The introductions of the categories. There are none.
extension MUIOnboardingTip {
    public var title: String? { nil }
    public var message: String? { nil }
    public var primaryActionTitle: String? { nil }
    public var secondaryActionTitle: String? { nil }
    public var showActionButtons: Bool { false }
    public var titleColor: NSColor? { nil }
    public var subtitleColor: NSColor? { nil }
    public var backgroundColor: NSColor? { nil }
    public var accessibilityIdentifier: String { "MUIOnboardingTip.\(rawValue)" }
    public func badgeCountInformationLabel(withPrimaryUnreadCount primary: Int, otherUnreadCount other: Int) -> String {
        "\(primary) unread here, \(other) in other categories"
    }
}

// The errors of Mail's shortcuts. GUESS: which general error is nearest.
extension AppIntentError {
    public static var activeDraftNotFound: AppIntentError { Unrecoverable.entityNotFound }
    public static var cannotUnsubscribe: AppIntentError { Unrecoverable.notAllowed }
    public static var incompleteAttachments: AppIntentError { Unrecoverable.partialFailure }
    public static var invalidMailMessageEntityID: AppIntentError { Unrecoverable.entityNotFound }
    public static var noActiveAccounts: AppIntentError { UserActionRequired.accountSetup }
    public static var noMessagesFound: AppIntentError { Unrecoverable.entityNotFound }
    public static var undoSendFailed: AppIntentError { Unrecoverable.unknown }
}
