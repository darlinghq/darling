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
    // GUESS: Custom Spotlight attribute key names, title/description fallback behavior,
    // and storing only sorted propertyDictionary keys (raw `Any` values may not conform to NSSecureCoding).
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
        if self.title == nil {
            self.title = displayTitle
        }
        if self.contentDescription == nil, let subtitle = displaySubtitle {
            self.contentDescription = subtitle
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityInstanceIdentifier") {
            setValue(entityInstanceIdentifier as NSString, forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityTypeIdentifier") {
            setValue(entityTypeIdentifier as NSString, forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityTitle") {
            setValue(displayTitle as NSString, forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntitySubtitle") {
            setValue(displaySubtitle.map { $0 as NSString }, forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityDisplaySynonyms") {
            setValue(displaySynonyms.isEmpty ? nil : (displaySynonyms as NSArray), forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityTypeDisplayName") {
            setValue(typeDisplayName.map { $0 as NSString }, forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityTypeDisplaySynonyms") {
            setValue(typeDisplaySynonyms.isEmpty ? nil : (typeDisplaySynonyms as NSArray), forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityPriority") {
            setValue(NSNumber(value: priority), forCustomKey: key)
        }
        if let key = CSCustomAttributeKey(keyName: "_kMDItemAppEntityPropertyKeys") {
            setValue(propertyDictionary.isEmpty ? nil : (Array(propertyDictionary.keys).sorted() as NSArray), forCustomKey: key)
        }
    }
}
