// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The identifier under which Mail gives a message to the system: five fields, joined by "%". They are the version, the
// bundle, a number for the file protection, the message and a unique part. PROVENANCE.md lists where this comes from.

import EmailDaemonShims
import Foundation

public struct MailMessageEntityID {
    public enum Version {
        public static var mailEntityVersion: String { "1" }
        public static var searchIndexerEntityVersion: String { "2" }
    }

    public static var delimiter: String { "%" }

    // The position in this list, from 1, is the number in the identifier.
    private static let protections: [NSFileProtectionType] = [
        .complete, .completeUnlessOpen, .completeUntilFirstUserAuthentication, .none,
    ]

    // As on macOS, a change of one of these does not change the others.
    public var mailMessageID: String
    public var uniqueIdentifier: String
    public var encodedID: String
    public let version: String
    public let protectionClass: NSFileProtectionType
    public let bundleID: String

    public init(mailMessageID: String, uniqueIdentifier: String, fileProtectionType: NSFileProtectionType) {
        self.mailMessageID = mailMessageID
        self.uniqueIdentifier = uniqueIdentifier
        version = Version.mailEntityVersion
        protectionClass = fileProtectionType
        bundleID = "com.apple.mail"
        let number = (Self.protections.firstIndex(of: fileProtectionType) ?? 2) + 1
        encodedID = [version, "1", String(number), mailMessageID, uniqueIdentifier].joined(separator: Self.delimiter)
    }

    public init?(with encodedID: String) {
        let fields = encodedID.components(separatedBy: Self.delimiter)
        guard fields.count == 5 else { return nil }
        self.encodedID = encodedID
        version = fields[0]
        bundleID = fields[1]  // as written: "1", not the bundle identifier
        // Compared as text: "02" is not 2.
        protectionClass = Self.protections[Self.protections.indices.first { String($0 + 1) == fields[2] } ?? 2]
        mailMessageID = fields[3]
        uniqueIdentifier = fields[4]
    }

    // Darling's EMMessage is a stub with nothing to read, so all messages get the same identifier, with empty parts.
    public init(using message: EMMessage) {
        NSLog("EmailDaemon: cannot read the message, its identifier is the same as that of every other message")
        self.init(mailMessageID: "", uniqueIdentifier: "", fileProtectionType: .completeUntilFirstUserAuthentication)
    }
}
