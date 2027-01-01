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

@_spi(Darling) import AppIntents
import AppKit
import Foundation

// Provenance: rung 3 (Apple public AppIntents documentation for DisplayRepresentation.Image)
// and rung 5 (Shortcuts import). Mirrors _AppIntents_UIKit/src/Image.swift for AppKit types.
@available(macOS 13.0, *)
extension DisplayRepresentation.Image {
    /// A system symbol in the given AppKit color and symbol configuration.
    // GUESS: mirrors _AppIntents_UIKit/src/Image.swift (never nil; delegates color and configuration
    // serialization to NSSecureCoding via NSKeyedArchiver, storing empty Data if a configuration
    // cannot be archived so a configured image remains distinct from an unconfigured one).
    public init?(
        systemName name: String,
        tintColor: NSColor? = nil,
        symbolConfiguration: NSImageSymbolConfiguration? = nil
    ) {
        self.init(
            systemName: name,
            archivedTintColor: tintColor.flatMap(archive),
            archivedSymbolConfiguration: symbolConfiguration.map { archive($0) ?? Data() }
        )
    }
}

private func archive(_ object: NSObject) -> Data? {
    try? NSKeyedArchiver.archivedData(withRootObject: object, requiringSecureCoding: true)
}
