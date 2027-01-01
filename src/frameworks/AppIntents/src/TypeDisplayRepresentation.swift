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

/// The name people see for a type, with a form that counts instances.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct TypeDisplayRepresentation: ExpressibleByStringLiteral, Sendable {
    /// The type's name for one instance.
    public var name: LocalizedStringResource

    /// The text for a number of instances, if the type has one.
    public var numericFormat: LocalizedStringResource?

    private var otherNames: [LocalizedStringResource] = []

    /// Other names people use for the type.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public var synonyms: [LocalizedStringResource] {
        get { otherNames }
        set { otherNames = newValue }
    }

    /// Names a type.
    public init(name: LocalizedStringResource, numericFormat: LocalizedStringResource? = nil) {
        self.name = name
        self.numericFormat = numericFormat
    }

    /// Names a type that has other names too.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public init(name: LocalizedStringResource, numericFormat: LocalizedStringResource? = nil,
                synonyms: [LocalizedStringResource] = []) {
        self.init(name: name, numericFormat: numericFormat)
        otherNames = synonyms
    }

    /// Names a type with the literal, without a numeric format.
    public init(stringLiteral value: String) {
        self.init(name: LocalizedStringResource(stringLiteral: value))
    }
}
