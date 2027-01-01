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

import AppIntents
import AppKit
import ObjectiveC

// Provenance: rung 5 (demand analysis of App Store, Shortcuts, and Freeform imports).
// The class, initializer, and NSView methods are private on macOS; their signatures are fixed
// by the imported mangled names. GUESS: availability version, storage of the entity identifier
// and visual state, and updating the associated annotation's state in place.

/// An annotation associating an `NSView` with an `AppEntity` and its visual state.
@available(macOS 15.4, *)
public class AppEntityViewAnnotation {
    /// The identifier of the annotated entity.
    public let entityIdentifier: EntityIdentifier

    /// The current visual state of the annotated entity.
    public var state: AppEntityVisualState

    /// Creates an annotation for the given entity and visual state.
    public init<Entity: AppEntity>(entity: Entity, state: AppEntityVisualState = []) {
        self.entityIdentifier = EntityIdentifier(for: entity)
        self.state = state
    }
}

private let annotationKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))

@available(macOS 15.4, *)
extension NSView {
    /// Attaches an entity view annotation to this view and mirrors its entity identifier into
    /// `appEntityIdentifier`. The annotation storage is independent of later `appEntityIdentifier`
    /// mutations so `NSView.swift` stays decoupled.
    @MainActor @preconcurrency
    public func annotate(with annotation: AppEntityViewAnnotation) {
        objc_setAssociatedObject(self, annotationKey, annotation, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
        appEntityIdentifier = annotation.entityIdentifier
    }

    /// Updates the visual state of the annotation currently attached to this view, if any.
    @MainActor @preconcurrency
    public func updateAppEntityAnnotation(with state: AppEntityVisualState) {
        if let annotation = objc_getAssociatedObject(self, annotationKey) as? AppEntityViewAnnotation {
            annotation.state = state
        }
    }
}
