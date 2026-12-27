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

// How an entity looks at the moment: what an application says together with the entity that one of its views shows.
// It is not public API. The initializer and the conformance to SetAlgebra are known from the symbols that applications
// import. GUESS: the default values, the availability, that the type is Sendable and an OptionSet, and its raw values.
@available(macOS 15.4, iOS 18.4, *)
public struct AppEntityVisualState: OptionSet, Sendable {
    public let rawValue: Int

    public init(rawValue: Int) { self.rawValue = rawValue }

    public init(isSelected: Bool = false, isHighlighted: Bool = false, isFocused: Bool = false, isDisabled: Bool = false,
                isEditing: Bool = false, isPrimary: Bool = false) {
        let states = [isSelected, isHighlighted, isFocused, isDisabled, isEditing, isPrimary]
        rawValue = states.enumerated().reduce(0) { $1.element ? $0 | 1 << $1.offset : $0 }
    }
}
