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
