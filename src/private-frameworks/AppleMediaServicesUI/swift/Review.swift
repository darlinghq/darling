// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The window in which the App Store asks for a review. Darling has no service to send a review to, so the request
// fails with an error and no window is shown. PROVENANCE.md lists where the names come from.

import AppKit
import AppleMediaServicesUIShims
import Foundation

open class ReviewData: NSObject {}

open class ReviewLockupStyle: NSObject {}

open class ReviewLockupDetails: NSObject {
    public let name: String
    public let itemDescription: String?
    public let artworkURLTemplate: String?

    public init(name: String, itemDescription: String?, artworkURLTemplate: String?) {
        self.name = name
        self.itemDescription = itemDescription
        self.artworkURLTemplate = artworkURLTemplate
    }
}

open class ReviewContext: NSObject {
    public let lockupDetails: ReviewLockupDetails?
    public let clientInfo: AMSProcessInfo?
    public let itemIdentifier: String
    public let itemVersion: String?

    public init(
        accentColor: NSColor?, lockupStyle: ReviewLockupStyle?, lockupDetails: ReviewLockupDetails?,
        mediaTaskType: AMSMediaTaskType?, clientInfo: AMSProcessInfo?, itemIdentifier: String, itemVersion: String?
    ) {
        self.lockupDetails = lockupDetails
        self.clientInfo = clientInfo
        self.itemIdentifier = itemIdentifier
        self.itemVersion = itemVersion
    }
}

public enum ReviewResult {
    case success(data: ReviewData)
    case cancelled
    case failure(error: Error)
}

open class ReviewCoordinator {
    public init() {}

    open func presentReviewComposer(
        window: NSWindow, context: ReviewContext, bag: AMSBagProtocol
    ) async throws -> ReviewResult {
        NSLog("AppleMediaServicesUI: no review service, not asking for a review of %@", context.itemIdentifier)
        return .failure(error: CocoaError(.featureUnsupported))
    }
}
