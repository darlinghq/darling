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

/// A type that has a name to show.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol TypeDisplayRepresentable {
    /// The type's name.
    static var typeDisplayRepresentation: TypeDisplayRepresentation { get }
}

/// A type whose instances can be shown.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol InstanceDisplayRepresentable: CustomLocalizedStringResourceConvertible {
    /// What to show for this instance.
    var displayRepresentation: DisplayRepresentation { get }

    /// What to show for this instance when only some components are needed.
    // The signature is not in Apple's documentation; it is read from the names applications import.
    func displayRepresentation(with components: DisplayRepresentation.Components) async -> DisplayRepresentation
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension InstanceDisplayRepresentable {
    /// The title of the instance's representation.
    // GUESS: the documentation says that there is a default, not what it is.
    public var localizedStringResource: LocalizedStringResource { displayRepresentation.title }

    /// The whole representation.
    // GUESS: the default is not documented; components that were not asked for do no harm.
    public func displayRepresentation(with components: DisplayRepresentation.Components) async
        -> DisplayRepresentation { displayRepresentation }
}

/// A type that has a name to show and whose instances can be shown.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol DisplayRepresentable: InstanceDisplayRepresentable, TypeDisplayRepresentable {
}

/// A type with a fixed set of values, each with its own representation.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol CaseDisplayRepresentable: CustomLocalizedStringResourceConvertible, CaseIterable, Hashable {
    /// What to show for each value.
    static var caseDisplayRepresentations: [Self: DisplayRepresentation] { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension CaseDisplayRepresentable {
    /// The title of the value's representation.
    // GUESS: the documentation says that there is a default, not what it is. A value that is missing from the
    // dictionary is described by its name.
    public var localizedStringResource: LocalizedStringResource {
        Self.caseDisplayRepresentations[self]?.title ?? LocalizedStringResource(stringLiteral: String(describing: self))
    }
}

/// A type with a name to show and a fixed set of values that can be shown.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol StaticDisplayRepresentable: CaseDisplayRepresentable, TypeDisplayRepresentable {
}
