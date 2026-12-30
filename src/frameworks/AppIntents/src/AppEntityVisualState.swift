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

// Provenance: rung 5 (demand analysis of Shortcuts, Freeform, Books, and App Store imports).
// The type and initializer signature are fixed by the imported mangled symbols; individual bit
// assignments and OptionSet conformance are GUESSes because the API is private on macOS.

/// The visual state flags of an entity shown in a view.
@available(macOS 15.4, iOS 18.4, watchOS 11.4, tvOS 18.4, *)
public struct AppEntityVisualState: OptionSet, Hashable, Sendable {
    public let rawValue: UInt

    public init(rawValue: UInt) {
        self.rawValue = rawValue
    }

    public static let selected = AppEntityVisualState(rawValue: 1 << 0)
    public static let highlighted = AppEntityVisualState(rawValue: 1 << 1)
    public static let focused = AppEntityVisualState(rawValue: 1 << 2)
    public static let disabled = AppEntityVisualState(rawValue: 1 << 3)
    public static let editing = AppEntityVisualState(rawValue: 1 << 4)
    public static let primary = AppEntityVisualState(rawValue: 1 << 5)

    /// Creates a visual state from boolean flags for each state component.
    public init(
        isSelected: Bool = false,
        isHighlighted: Bool = false,
        isFocused: Bool = false,
        isDisabled: Bool = false,
        isEditing: Bool = false,
        isPrimary: Bool = false
    ) {
        var raw: UInt = 0
        if isSelected { raw |= Self.selected.rawValue }
        if isHighlighted { raw |= Self.highlighted.rawValue }
        if isFocused { raw |= Self.focused.rawValue }
        if isDisabled { raw |= Self.disabled.rawValue }
        if isEditing { raw |= Self.editing.rawValue }
        if isPrimary { raw |= Self.primary.rawValue }
        self.rawValue = raw
    }
}
