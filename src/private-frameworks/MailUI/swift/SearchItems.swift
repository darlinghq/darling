// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import MailUIShims
import os

/// Something that a search in Mail suggests.
// Darling's suggestion classes are stubs without data, so no item can be made from one: all the initializers give nil.
public enum SearchItem: Hashable {
    public struct Generic: Hashable {
        public let title: String
        public let attributedTitle: NSAttributedString
        public let count: Int
        public let image: NSImage
        public let imageTintColor: NSColor?
        public let isRecent: Bool
        public init?(suggestion: MUIGenericSuggestion) { return nil }
    }

    public struct Contact: Hashable {
        public let name: String
        public let emailAddresses: [String]
        public init?(suggestion: MUIContactSuggestion) { return nil }
    }

    public struct Document: Hashable {
        public let name: String?
        public let date: String?
        public let fileURL: URL
        public let senders: [ECEmailAddress]?
        public init?(suggestion: MUIDocumentSuggestion) { return nil }
    }

    public struct Link: Hashable {
        public let title: String
        public let url: URL
        public let messageID: String
        public let richLinkID: String
        public let senders: [ECEmailAddress]?
        public init?(suggestion: MUILinkSuggestion) { return nil }
    }

    public struct Location: Hashable {
        public let address: String?
        public let senders: [ECEmailAddress]?
        public init?(suggestion: MUILocationSuggestion) { return nil }
    }

    case allMailboxes(Generic)
    case contact(Contact)
    case document(Document)
    case link(Link)
    case location(Location)
    case recent(Generic)
    case suggestion(Generic)

    public var accessibilityDescription: String {
        switch self {
        case .allMailboxes(let item), .recent(let item), .suggestion(let item): return item.title
        case .contact(let contact): return contact.name
        case .document(let document): return document.name ?? document.fileURL.lastPathComponent
        case .link(let link): return link.title
        case .location(let location): return location.address ?? ""
        }
    }
}

/// The suggestions of a search, in sections. It stays empty, because there are no items.
public struct GroupedSearchItems {
    public struct Section {
        public enum Kind: Hashable {
            case topHits, contacts, suggestions, documents, links, locations, recentSearches, allMailboxes

            /// The heading. Our own texts.
            public var title: String? {
                switch self {
                case .topHits: return "Best Results"
                case .contacts: return "Contacts"
                case .suggestions: return "Suggested Searches"
                case .documents: return "Files"
                case .links: return "Web Links"
                case .locations: return "Places"
                case .recentSearches: return "Earlier Searches"
                case .allMailboxes: return nil
                }
            }
        }

        public let kind: Kind
        public let items: [SearchItem]
    }

    public struct SectionCache {
        public var items = GroupedSearchItems()

        public init(sortedSectionKinds: [(Section.Kind, MUISearchSuggestionCategory)],
                    makeItem: @escaping (MUISearchSuggestion) -> SearchItem?) {}

        public func cachedSections() -> [Section] { [] }
    }

    public static let logger = Logger.mailUILogger(for: GroupedSearchItems.self)

    public mutating func beginUpdate() {}
    public mutating func endUpdateAndRemoveOldSections() {}
    public mutating func replaceSections(with suggestions: [MUISearchSuggestion]) {
        if !suggestions.isEmpty { NSLog("MailUI: %ld search suggestions are not shown", suggestions.count) }
    }
    public mutating func remove(_ suggestion: MUISearchSuggestion) {}
    public mutating func removeAll() {}
    public mutating func removeShowAllMailboxesSections() {}
    public func containsAllMailboxesSuggestion() -> Bool { false }
    public func suggestions(in category: MUISearchSuggestionCategory) -> [MUISearchSuggestion] { [] }
    public subscript(suggestion: MUISearchSuggestion) -> SearchItem? { nil }
    public subscript(item: SearchItem) -> MUISearchSuggestion? { nil }
}
