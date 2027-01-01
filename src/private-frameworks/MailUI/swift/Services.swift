// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CoreLocation
import MailUIShims

// Pictures and details that Mail can do without. macOS gives none either when it cannot make one.

public final class DocumentThumbnailGenerator {
    public static func generateThumbnail(url: URL, scale: CGFloat) async -> NSImage? { nil }
}

public enum LocationSnapshotGenerator {
    public static func getLocationFromAddress(address: String) async -> CLPlacemark? { nil }
    public static func generateThumbnail(placemark: CLPlacemark, address: String) async -> NSImage? { nil }
}

public class RichLinkMetadataGenerator {
    public init(messageRepository: EMMessageRepository?) {}
}

// In an extension: Mail calls the method directly, not through the class.
extension RichLinkMetadataGenerator {
    // The name is spelled like this.
    public func retreiveMetadata(for identifier: String, messageID: String,
                                 handler: @escaping (LPLinkMetadata?) -> Void) {
        handler(nil)
    }
}

/// Sends feedback about summaries to Apple. Darling does not.
public class CatchUpFeedbackController: NSObject {
    public class func provideAutomaticSummaryFeedback(type: MUICatchUpFeedbackType, message: MFLibraryMessage,
                                                      sourceViewController: NSViewController) async {
        NSLog("MailUI: feedback about summaries is not sent")
    }
}

/// Remembers when each category was last looked at.
// GUESS: only while Mail runs. macOS seems to share the dates between devices, and says how many messages are new; here
// the updaters of the configuration are not called.
public class MUILastSeenBucketHelper: NSObject {
    public struct Configuration {
        public init(messageRepository: EMMessageRepository, mailboxRepository: EMMailboxRepository,
                    mailboxCategoryStorage: EMMailboxCategoryCloudStorage,
                    predicateUpdater: @escaping (NSPredicate) -> NSPredicate?,
                    unseenCountUpdater: @escaping (Int, MUIBucket) -> Void) {}
    }

    private var dates: [Int: EFPair<NSDate, NSDate>] = [:]

    public init(mailboxes: [EMMailbox], configuration: Configuration) {}
}

// In an extension: Mail calls these methods directly, not through the class.
extension MUILastSeenBucketHelper {
    public func update(mailboxes: [EMMailbox]) {}
    public func clearState() { dates = [:] }
    public func lastSeenDates(for bucket: MUIBucket) -> EFPair<NSDate, NSDate> { dates[bucket.rawValue] ?? EFPair() }
    public func setlastSeenDates(_ pair: EFPair<NSDate, NSDate>?, for bucket: MUIBucket) {
        dates[bucket.rawValue] = pair
    }
    public func updateLastSeenDates(_ pair: EFPair<NSDate, NSDate>, forMailboxes mailboxes: [EMMailbox],
                                    bucket: MUIBucket) {
        dates[bucket.rawValue] = pair
    }
}
