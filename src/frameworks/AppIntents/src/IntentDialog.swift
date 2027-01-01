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

/// What the system shows or says when an intent asks for something or has finished.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentDialog: ExpressibleByStringInterpolation, Sendable {
    let full: LocalizedStringResource
    let supporting: LocalizedStringResource?
    let systemImageName: String?

    private init(_ full: LocalizedStringResource, supporting: LocalizedStringResource?, systemImageName: String?) {
        self.full = full
        self.supporting = supporting
        self.systemImageName = systemImageName
    }

    /// A dialog with one text.
    public init(_ string: LocalizedStringResource) {
        self.init(string, supporting: nil, systemImageName: nil)
    }

    /// A dialog with a text that stands alone, and one that goes with something shown.
    public init(full: LocalizedStringResource, supporting: LocalizedStringResource) {
        self.init(full, supporting: supporting, systemImageName: nil)
    }

    /// A dialog with one text and a system symbol.
    @available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
    public init(full: LocalizedStringResource, systemImageName: String) {
        self.init(full, supporting: nil, systemImageName: systemImageName)
    }

    /// A dialog with both texts and a system symbol.
    @available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
    public init(full: LocalizedStringResource, supporting: LocalizedStringResource, systemImageName: String) {
        self.init(full, supporting: supporting, systemImageName: systemImageName)
    }

    /// A dialog with the literal as its text.
    public init(stringLiteral value: String) {
        self.init(LocalizedStringResource(stringLiteral: value))
    }

    /// A dialog with the interpolated literal as its text, localized as a LocalizedStringResource is.
    public init(stringInterpolation: String.LocalizationValue.StringInterpolation) {
        self.init(LocalizedStringResource(stringInterpolation: stringInterpolation))
    }
}
