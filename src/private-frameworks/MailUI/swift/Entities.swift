// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import EmailDaemon
import Foundation
import MailUIShims

// People and messages as Mail's shortcuts pass them.

extension IntentPerson {
    /// The name, or else the address.
    public var displayString: String { String(localized: displayRepresentation.title) }

    public var rawEmailAddress: String? {
        if case .emailAddress(let address)? = handle?.value { return address }
        return nil
    }
}

extension Array where Element == IntentPerson {
    public var emailAddresses: [String] { compactMap(\.rawEmailAddress) }
}

extension ECEmailAddressConvertible {
    // Darling's address classes are stubs with nothing to read.
    public var intentPerson: IntentPerson {
        NSLog("MailUI: cannot read the address, the person has no name and no address")
        return IntentPerson(identifier: .unknown, name: .unknown, handle: nil)
    }
}

extension CSSearchableItem {
    // Darling's attribute set has no senders and recipients.
    public var senderIntentPerson: IntentPerson? { nil }
    public var toIntentPersons: [IntentPerson] { [] }
    public var ccIntentPersons: [IntentPerson] { [] }
    public var bccIntentPersons: [IntentPerson] { [] }

    /// The entity in the item's identifier; any other identifier is taken as that of the message. One with "%" in it does
    /// not survive the way through `encodedID`, see EmailDaemon.
    public var mailMessageEntityID: MailMessageEntityID {
        MailMessageEntityID(with: uniqueIdentifier)
            ?? MailMessageEntityID(mailMessageID: uniqueIdentifier, uniqueIdentifier: "",
                                   fileProtectionType: .completeUntilFirstUserAuthentication)
    }
}

extension CSSearchableItemAttributeSet {
    public var additionalRecipientEmailAddresses: [String]? { nil }
    public var hiddenAdditionalRecipientEmailAddresses: [String]? { nil }
}

extension String {
    /// The message in the identifier of an entity; any other text as it is.
    public var mailMessageID: String { MailMessageEntityID(with: self)?.mailMessageID ?? self }

    /// The unique part of the identifier of an entity; any other text as it is.
    public var uniqueIdentifier: String { MailMessageEntityID(with: self)?.uniqueIdentifier ?? self }

    public static func encodeMessageID(using item: CSSearchableItem) -> String { item.mailMessageEntityID.encodedID }
}

// Darling's repository is a stub without messages, so none is found.
extension EMMessageRepository {
    public func message(forMailMessageEntityID identifier: MailMessageEntityID) throws -> EMMessage {
        throw AppIntentError.noMessagesFound
    }

    public func messageObjectIDs(forMailMessageEntityIDs identifiers: [MailMessageEntityID]) throws -> [EMMessageObjectID] { [] }
}
