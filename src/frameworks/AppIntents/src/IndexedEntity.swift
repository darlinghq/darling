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

import CoreSpotlight
import Foundation
import UniformTypeIdentifiers

/// An entity that can go into the Spotlight index.
// CoreSpotlight's setter of a standard attribute, which removes the attribute for nil.
@objc private protocol _CSStandardAttributes {
    @objc(_csSetCopiedObject:forKey:) func setStandardAttribute(_ value: NSObject?, forKey key: NSString)
}

@available(macOS 15.0, iOS 18.0, *)
public protocol IndexedEntity: AppEntity {
    /// What the index holds about the entity.
    var attributeSet: CSSearchableItemAttributeSet { get }

    /// Whether search results leave the entity out.
    @available(macOS 15.4, iOS 18.4, *)
    var hideInSpotlight: Bool { get }
}

@available(macOS 15.0, iOS 18.0, *)
extension IndexedEntity {
    /// The title, subtitle and image of the display representation.
    // GUESS: the content type, and that an image named by a file or symbol name is left out.
    public var attributeSet: CSSearchableItemAttributeSet {
        let display = displayRepresentation
        let attributes = CSSearchableItemAttributeSet(contentType: UTTypeReference(UTType.item.identifier)!)
        attributes.title = String(localized: display.title)
        attributes.contentDescription = display.subtitle.map { String(localized: $0) }
        switch display.image?.source {
        case .data(let data):
            attributes.thumbnailData = data
        case .url(let url), .sizedURL(let url, width: _, height: _):
            attributes.thumbnailURL = url
        case .named, .systemName, nil:
            break
        }
        return attributes
    }

    @available(macOS 15.4, iOS 18.4, *)
    public var hideInSpotlight: Bool { false }
}

@available(macOS 15.0, iOS 18.0, *)
extension CSSearchableItem {
    /// Associates an indexed app entity with this searchable item's attribute set.
    public func associateAppEntity<T: IndexedEntity>(_ entity: T, priority: Int = 0) {
        attributeSet.associateAppEntity(entity, priority: priority)
    }

    /// Associates an indexed app entity with this searchable item's attribute set.
    // GUESS: Undocumented overload matching imported symbol; availability mirrors associateAppEntity(_:priority:).
    public func associate<T: IndexedEntity>(appEntity: T, priority: Int = 0) {
        attributeSet.associateAppEntity(appEntity, priority: priority)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension CSSearchableItemAttributeSet {
    /// Associates an indexed app entity with this attribute set.
    // GUESS: Passes an empty propertyDictionary because Darling does not serialize entity properties into Spotlight.
    public func associateAppEntity<T: IndexedEntity>(_ entity: T, priority: Int = 0) {
        let display = entity.displayRepresentation
        let typeDisplay = T.typeDisplayRepresentation
        associate(
            entityInstanceIdentifier: entity.id.entityIdentifierString,
            entityTypeIdentifier: T.persistentIdentifier,
            displayTitle: String(localized: display.title),
            displaySubtitle: display.subtitle.map { String(localized: $0) },
            displaySynonyms: display.synonyms.map { String(localized: $0) },
            typeDisplayName: String(localized: typeDisplay.name),
            typeDisplaySynonyms: typeDisplay.synonyms.map { String(localized: $0) },
            propertyDictionary: [:],
            priority: priority
        )
    }

    /// Associates app entity metadata with this attribute set.
    // The key names, and that title and contentDescription are left alone, were observed with
    // associateAppEntity on macOS 26.7.3.
    // macOS 26.7.3 puts these keys among the standard attributes, not the custom ones, which may not start with kMD.
    private func _setAttribute(_ value: NSObject?, _ key: String) {
        unsafeBitCast(self, to: _CSStandardAttributes.self).setStandardAttribute(value, forKey: key as NSString)
    }

    // GUESS: the key of the property names, and storing only the sorted names (the values may not
    // conform to NSSecureCoding).
    public func associate(
        entityInstanceIdentifier: String,
        entityTypeIdentifier: String,
        displayTitle: String,
        displaySubtitle: String? = nil,
        displaySynonyms: [String] = [],
        typeDisplayName: String? = nil,
        typeDisplaySynonyms: [String] = [],
        propertyDictionary: [String: Any] = [:],
        priority: Int = 0
    ) {
        _setAttribute(entityInstanceIdentifier as NSString, "_kMDItemAppEntityInstanceIdentifier")
        _setAttribute(entityTypeIdentifier as NSString, "_kMDItemAppEntityTypeIdentifier")
        _setAttribute(displayTitle as NSString, "kMDItemAppEntityTitle")
        _setAttribute(displaySubtitle.map { $0 as NSString }, "kMDItemAppEntitySubtitle")
        _setAttribute(displaySynonyms.isEmpty ? nil : (displaySynonyms as NSArray), "kMDItemAppEntityDisplayRepresentationSynonyms")
        _setAttribute(typeDisplayName.map { $0 as NSString }, "_kMDItemAppEntityTypeDisplayRepresentationName")
        _setAttribute(typeDisplaySynonyms.isEmpty ? nil : (typeDisplaySynonyms as NSArray), "_kMDItemAppEntityTypeDisplayRepresentationSynonyms")
        _setAttribute(NSNumber(value: priority), "_kMDItemAppEntityPriority")
        _setAttribute(propertyDictionary.isEmpty ? nil : (Array(propertyDictionary.keys).sorted() as NSArray), "_kMDItemAppEntityPropertyKeys")
    }
}
