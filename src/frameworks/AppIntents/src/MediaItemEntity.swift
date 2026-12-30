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

/// A media item representation supplied by a `MediaItemRepresentableEntity`.
// GUESS: availability, additional ItemType cases, and stored property visibility beyond imported symbols.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct IntentMediaItem: Hashable, @unchecked Sendable {
    /// The kind of media item represented.
    public enum ItemType: Hashable, Sendable {
        case podcastShow
        case podcastEpisode
        case podcastStation
    }

    public let identifier: String?
    public let title: String?
    public let type: ItemType
    public let image: Data?
    public let artist: String?
    public let url: URL?

    public init(
        identifier: String? = nil,
        title: String? = nil,
        type: ItemType,
        image: Data? = nil,
        artist: String? = nil,
        url: URL? = nil
    ) {
        self.identifier = identifier
        self.title = title
        self.type = type
        self.image = image
        self.artist = artist
        self.url = url
    }
}

/// An app entity that can describe itself as a media item for system playback surfaces.
// GUESS: availability and that no additional requirements exist beyond imported descriptors.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol MediaItemRepresentableEntity: AppEntity {
    var mediaRepresentation: IntentMediaItem { get }
}
