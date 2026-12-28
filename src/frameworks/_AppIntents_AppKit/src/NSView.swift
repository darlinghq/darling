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

@_exported import AppIntents
import AppKit
import ObjectiveC

// What AppIntents adds to AppKit: a cross-import overlay. With -enable-cross-import-overlays, the compiler imports it
// in place of AppIntents where a client imports both modules. That is why it re-exports AppIntents. Nothing in Darling
// looks for the entities of views: a view keeps the identifier that it is given.

// The identifier as an object, which a view can hold.
private final class EntityIdentifierBox {
    let identifier: EntityIdentifier

    init(_ identifier: EntityIdentifier) { self.identifier = identifier }
}

// The address under which a view holds its box. It is used for as long as the program runs.
private let boxKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))

private final class ProviderBox {
    let provider: (NSView, AppEntityUIElementsContext) -> [AppEntityUIElement]

    init(_ provider: @escaping (NSView, AppEntityUIElementsContext) -> [AppEntityUIElement]) { self.provider = provider }
}

private let providerKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))

// GUESS: the version, and that the property behaves like UIView's. The property is known only from the name of its
// setter in what programs import, which gives its type. It is not public API on macOS: the SDK of macOS 26 does
// not have it (https://github.com/cristim/darling/actions/runs/51994315170), and the documentation only mentions it, on
// the page of appEntityUIElementProvider. That one is from macOS 15.4, and UIView's property of this name, whose page
// describes the main actor and what nil does, is from iOS 18.4.
@available(macOS 15.4, *)
extension NSView {
    /// The entity that the view shows, or nil for none.
    @MainActor @preconcurrency
    public var appEntityIdentifier: EntityIdentifier? {
        get { (objc_getAssociatedObject(self, boxKey) as? EntityIdentifierBox)?.identifier }
        set {
            objc_setAssociatedObject(self, boxKey, newValue.map { EntityIdentifierBox($0) },
                                     .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
        }
    }

    /// What describes the parts of the view that show entities, or nil for none.
    // Nothing in Darling asks for them, so the closure is kept and never called.
    @MainActor @preconcurrency
    public var appEntityUIElementProvider: ((NSView, AppEntityUIElementsContext) -> [AppEntityUIElement])? {
        get { (objc_getAssociatedObject(self, providerKey) as? ProviderBox)?.provider }
        set {
            objc_setAssociatedObject(self, providerKey, newValue.map { ProviderBox($0) },
                                     .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
        }
    }
}
