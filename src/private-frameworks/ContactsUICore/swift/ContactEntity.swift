// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import Contacts

/// A contact, for intents.
public struct ContactEntity: AppEntity {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Contact" }
    public static var defaultQuery: ContactEntityQuery { ContactEntityQuery() }

    public let id: String
    let name: String?

    public var displayRepresentation: DisplayRepresentation {
        guard let name else { return "No Name" }
        return DisplayRepresentation(title: "\(name)")
    }
}

/// Finds contacts by identifier or by name.
public struct ContactEntityQuery: EntityStringQuery {
    public init() {}

    public func entities(for identifiers: [String]) async throws -> [ContactEntity] {
        let found = try find(CNContact.predicateForContacts(withIdentifiers: identifiers))
        return identifiers.compactMap { id in found.first { $0.id == id } }
    }

    public func entities(matching string: String) async throws -> [ContactEntity] {
        try find(CNContact.predicateForContacts(matchingName: string))
    }

    private func find(_ predicate: NSPredicate) throws -> [ContactEntity] {
        let style = CNContactFormatterStyle.fullName
        return try CNContactStore()
            .unifiedContacts(matching: predicate, keysToFetch: [CNContactFormatter.descriptorForRequiredKeys(for: style)])
            .map { ContactEntity(id: $0.identifier, name: CNContactFormatter.string(from: $0, style: style)) }
    }
}
