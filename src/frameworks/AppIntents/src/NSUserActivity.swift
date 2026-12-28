// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import ObjectiveC

// The identifier as an object, which an activity can hold.
private final class EntityIdentifierBox {
    let identifier: EntityIdentifier

    init(_ identifier: EntityIdentifier) { self.identifier = identifier }
}

// The address under which an activity holds its box. It is used for as long as the program runs.
private let boxKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))

// Nothing in Darling looks for the entities of activities: an activity keeps the identifier that it is given.
@available(macOS 15.2, *)
extension NSUserActivity {
    /// The entity that the activity is about, or nil for none.
    public var appEntityIdentifier: EntityIdentifier? {
        get { (objc_getAssociatedObject(self, boxKey) as? EntityIdentifierBox)?.identifier }
        set {
            objc_setAssociatedObject(self, boxKey, newValue.map { EntityIdentifierBox($0) },
                                     .OBJC_ASSOCIATION_RETAIN)
        }
    }
}
