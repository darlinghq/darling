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
import Foundation
import UIKit

@available(iOS 16.0, macCatalyst 16.0, tvOS 16.0, macOS 13.0, *)
extension DisplayRepresentation.Image {
    /// A system symbol in the given color and configuration.
    // QUIRK: the result is never nil, not even for an empty name or one that no symbol has. Two images are equal only
    // if the name, the color and the configuration are, and an encoded image keeps all three. A pattern color counts
    // as no color, but a configuration with one does not count as no configuration. Tier 2 (black-box), macOS 26.7.3:
    // https://github.com/cristim/darling/actions/runs/52040982489 and 52044005858, test appintents_uikit.
    // GUESS: two different configurations with patterns are equal here.
    public init?(systemName name: String, tintColor: UIColor? = nil,
                 symbolConfiguration: UIImage.SymbolConfiguration? = nil) {
        self.init(systemName: name, archivedTintColor: tintColor.flatMap(archive),
                  archivedSymbolConfiguration: symbolConfiguration.map { archive($0) ?? Data() })
    }
}

// Nil for what cannot be archived: a pattern, or a configuration with one.
private func archive(_ object: NSObject) -> Data? {
    try? NSKeyedArchiver.archivedData(withRootObject: object, requiringSecureCoding: true)
}
