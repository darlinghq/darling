//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.


import Foundation

// The types an application adopts so that the system can read and send its mail. None of them is in Apple's public
// documentation. Their names, and the names and types of their members, are read from the names Mail imports.
// GUESS: the availability, what the members mean, and which protocols a type refines beyond those Mail imports.

/// An intent that can get ready before it is performed.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol PreparableIntent: AppIntent {
    /// Gets the intent ready.
    func prepare() async throws
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension PreparableIntent {
    /// Does nothing.
    public func prepare() async throws {}
}

/// An account that sends and receives mail.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol MailAccount: AppEntity {
    /// The name of the account's owner.
    var displayName: String? { get set }
    /// The account's address.
    var emailAddress: String { get set }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension MailAccount {
    /// The name, with the address below it; the address alone if there is no name.
    // GUESS: that there is a default is read from the imports, not what it shows.
    public var displayRepresentation: DisplayRepresentation { mailRepresentation(displayName, emailAddress) }
}

/// Someone who sends or gets a message.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol MailAddressee: AppEntity {
    /// The person's name.
    var displayName: String? { get set }
    /// The person's address.
    var emailAddress: String { get set }

    /// Makes an addressee with a name and an address.
    init(displayName: String?, emailAddress: String)
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension MailAddressee {
    /// The name, with the address below it; the address alone if there is no name.
    // GUESS: that there is a default is read from the imports, not what it shows.
    public var displayRepresentation: DisplayRepresentation { mailRepresentation(displayName, emailAddress) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
private func mailRepresentation(_ name: String?, _ address: String) -> DisplayRepresentation {
    guard let name, !name.isEmpty else { return DisplayRepresentation(stringLiteral: address) }
    return DisplayRepresentation(title: LocalizedStringResource(stringLiteral: name),
                                 subtitle: LocalizedStringResource(stringLiteral: address))
}

/// A mailbox of an account.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol Mailbox: AppEntity {
    /// The type of the account.
    associatedtype Account: MailAccount

    /// The mailbox's name.
    var name: String { get set }
    /// The account that the mailbox belongs to, if it belongs to one.
    var account: Account? { get set }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Mailbox {
    /// The name.
    // GUESS: that there is a default is read from the imports, not what it shows.
    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(stringLiteral: name) }
}

/// A property that a message has or does not have.
// GUESS: Mail imports the type and none of its cases, so they are not known, and there are none here. The raw type is a
// guess too. The text is our own.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public enum MailMessageAttribute: AppEnum, Sendable {
    /// No text names an attribute.
    public init?(rawValue: String) { nil }

    public var rawValue: String { switch self {} }

    public static var allCases: [MailMessageAttribute] { [] }

    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Message Attribute" }

    public static var caseDisplayRepresentations: [MailMessageAttribute: DisplayRepresentation] { [:] }
}

/// A message.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol MailMessage: AppEntity {
    /// The type of the people who send and get the message.
    associatedtype Addressee: MailAddressee
    /// The type of the mailbox.
    associatedtype Mailbox: AppIntents.Mailbox
    /// The type of the account.
    associatedtype Account: MailAccount

    /// Who sent the message.
    var sender: Addressee { get set }
    /// Who the message is for.
    var to: [Addressee] { get set }
    /// Who gets a copy.
    var cc: [Addressee] { get set }
    /// Who gets a copy that the others do not know about.
    var bcc: [Addressee] { get set }
    /// Who gets an answer to the message.
    var replyTo: [Addressee] { get set }
    /// The subject.
    var subject: String? { get set }
    /// The text.
    var body: AttributedString? { get set }
    /// When the message was sent.
    var dateSent: Date { get set }
    /// When the message arrived.
    var dateReceived: Date { get set }
    /// Whether the message was read.
    var isRead: Bool { get set }
    /// Whether the message is junk.
    var isJunk: Bool { get set }
    /// What else is known about the message.
    var attributes: [MailMessageAttribute] { get set }
    /// The mailbox that the message is in.
    var mailbox: Mailbox? { get set }
    /// The account that the message belongs to.
    var account: Account? { get set }
}

/// An intent that sends a message.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol SendMailIntent: PreparableIntent {
    /// The type of the people who get the message.
    associatedtype Addressee: MailAddressee
    /// The type of the account.
    associatedtype Account: MailAccount
    /// The type of the message that is answered.
    associatedtype ReplyMessage: MailMessage

    /// Who the message is for.
    var to: [Addressee] { get set }
    /// Who gets a copy.
    var cc: [Addressee] { get set }
    /// Who gets a copy that the others do not know about.
    var bcc: [Addressee] { get set }
    /// The subject.
    var subject: String? { get set }
    /// The text.
    var body: AttributedString? { get set }
    /// The files that go with the message.
    var attachments: [IntentFile] { get set }
    /// The account that sends the message.
    var account: Account? { get set }
    /// The message that this one answers.
    var inReplyTo: ReplyMessage? { get set }
}

/// An intent that marks a message as read or unread.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol SetMailMessageIsReadIntent: PreparableIntent {
    /// The type of the message.
    associatedtype Message: MailMessage

    /// The message.
    var message: Message { get set }
    /// Whether the message is read afterwards.
    var read: Bool { get set }
}
