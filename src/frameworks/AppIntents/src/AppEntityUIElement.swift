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

/// A part of a view that shows an entity.
@available(macOS 15.4, iOS 18.4, watchOS 11.4, tvOS 18.4, *)
public struct AppEntityUIElement: Sendable {
    /// How the part is shown.
    public struct State: Sendable {
        /// Whether the part is selected.
        public var isSelected: Bool

        /// A state that is selected or not.
        public init(isSelected: Bool = false) { self.isSelected = isSelected }
    }

    /// The entity that is shown.
    public var identifier: EntityIdentifier
    /// Where it is, in the coordinates of the view.
    public var bounds: CGRect
    /// How it is shown.
    public var state: State
    /// The parts that this one is made of.
    public var subelements: [AppEntityUIElement]

    /// A part that shows the entity with an identifier.
    public init(identifier: EntityIdentifier, bounds: CGRect, state: State = .init(),
                subelements: [AppEntityUIElement] = []) {
        self.identifier = identifier
        self.bounds = bounds
        self.state = state
        self.subelements = subelements
    }

    /// A part that shows an entity.
    public init<Entity>(_ entity: Entity, bounds: CGRect, state: State = .init(),
                        subelements: [AppEntityUIElement] = []) where Entity: AppEntity {
        self.init(identifier: EntityIdentifier(for: entity), bounds: bounds, state: state, subelements: subelements)
    }
}

/// What the system asks a view for.
// Nothing in Darling asks, so there is no way to make one.
@available(macOS 15.4, iOS 18.4, watchOS 11.4, tvOS 18.4, *)
public struct AppEntityUIElementsContext: Sendable {
    /// Which parts are asked for.
    public enum ElementsRequest: Hashable, Sendable {
        /// The parts within a rectangle.
        case visible(rect: CGRect)
        /// The parts that are selected.
        case selected
    }

    /// The rectangle that the system looks at, in the coordinates of the view.
    public let bounds: CGRect
    /// What is asked for; a part belongs in the answer if one of the requests fits it.
    public let requests: Set<ElementsRequest>
}

private final class EntityIdentifierBox {
    let identifier: EntityIdentifier

    init(_ identifier: EntityIdentifier) { self.identifier = identifier }
}

// The address under which an activity holds its box. It is used for as long as the program runs.
private let boxKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))

@available(macOS 15.2, iOS 18.2, watchOS 11.2, tvOS 18.2, *)
extension NSUserActivity {
    /// The entity that the activity is about, or nil for none.
    // Kept for the program itself; it does not travel with the activity to another program.
    public var appEntityIdentifier: EntityIdentifier? {
        get { (objc_getAssociatedObject(self, boxKey) as? EntityIdentifierBox)?.identifier }
        set {
            objc_setAssociatedObject(self, boxKey, newValue.map { EntityIdentifierBox($0) },
                                     .OBJC_ASSOCIATION_RETAIN)
        }
    }
}
