// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import MailUIShims

// Darling has no search index, so nothing runs these queries. They are written in the documented syntax of metadata
// queries, with the keys of kMDItem attributes; the texts that macOS makes were not recorded.

private func quoted(_ text: String) -> String {
    "\"" + text.replacingOccurrences(of: "\\", with: "\\\\").replacingOccurrences(of: "\"", with: "\\\"") + "\""
}

/// Collects conditions for a search of messages.
public class CSQueryBuilder {
    private var predicates: [String] = []

    public init() {}

    public static var queryContext: CSUserQueryContext { CSUserQueryContext() }
    public static var searchIndexerQueryContext: CSUserQueryContext { CSUserQueryContext() }

    private func adding(_ predicate: String) -> Self {
        predicates.append(predicate)
        return self
    }

    public func addAppEntityIDPredicate(_ identifier: String) -> Self {
        adding("kMDItemAppEntityIdentifier == \(quoted(identifier))")
    }
    public func addAuthorPredicate(_ author: String) -> Self {
        adding("(kMDItemAuthors == \(quoted(author))cd || kMDItemAuthorEmailAddresses == \(quoted(author))cd)")
    }
    public func addConversationIDPredicate(_ identifier: String) -> Self {
        adding("kMDItemConversationID == \(quoted(identifier))")
    }
    public func addEmailPredicate() -> Self { adding("kMDItemContentType == \"public.email-message\"") }
    public func addIDPredicate(_ identifier: String) -> Self { adding("kMDItemIdentifier == \(quoted(identifier))") }
    public func addInboxPredicate() -> Self { adding("kMDItemMailboxes == \"inbox\"") }

    /// The query for messages that meet all conditions.
    public func build() -> String { predicates.joined(separator: " && ") }

    /// The query for messages that meet at least one condition.
    public func buildOr() -> String { predicates.joined(separator: " || ") }
}

/// One condition of a search for messages in a shortcut.
public enum MailMessageQueryComparator {
    case subject(String?)
    case senderEquals(String?, String)
    case isRead(Bool)
    case withinDateRange(Date, Date)
}

extension Array where Element == MailMessageQueryComparator {
    /// The query for messages that meet all conditions.
    public var mailMessageQuery: String {
        let conditions = compactMap { comparator -> String? in
            switch comparator {
            case .subject(let subject): return subject.map { "kMDItemSubject == \(quoted("*" + $0 + "*"))cd" }
            case .senderEquals(let name, let address):
                let byAddress = "kMDItemAuthorEmailAddresses == \(quoted(address))cd"
                return name.map { "(kMDItemAuthors == \(quoted($0))cd || \(byAddress))" } ?? byAddress
            case .isRead(let read): return "kMDItemUserIsRead == \(read ? 1 : 0)"
            case .withinDateRange(let start, let end):
                let range = "\(start.timeIntervalSinceReferenceDate), \(end.timeIntervalSinceReferenceDate)"
                return "InRange(kMDItemContentCreationDate, \(range))"
            }
        }
        return (["kMDItemContentType == \"public.email-message\""] + conditions).joined(separator: " && ")
    }
}
