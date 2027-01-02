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
import SwiftUI

// What AppIntents adds to SwiftUI: a cross-import overlay. With -enable-cross-import-overlays, the compiler imports it
// in place of AppIntents where a client imports both modules. That is why it re-exports AppIntents.
// These modifiers tell the system which entity a view shows, for Siri and Apple Intelligence. Darling has neither, and
// no documented API gives an application the entity back, so each modifier returns the view as it is.
// Not here yet: appEntityUIElements(_:), and ShortcutsLink for Mac Catalyst.
@available(macOS 15.4, iOS 18.4, *)
extension View {
    /// Associates the view with an entity, or with none for nil.
    nonisolated public func appEntityIdentifier(_ identifier: EntityIdentifier?) -> some View { self }

    /// Associates the items of a list with entities.
    nonisolated public func appEntityIdentifier<I: Hashable>(
        forSelectionType itemType: I.Type = I.self, identifier: @escaping @Sendable (I) -> EntityIdentifier?
    ) -> some View { self }

    // The next two are not public API. Their names and types are known from the symbols that applications import.
    // GUESS: their availability, that they are nonisolated, and that they do what appEntityIdentifier(_:) does.

    /// Associates the view with an entity in the given state.
    nonisolated public func appEntity<Entity: AppEntity>(_ entity: Entity, state: AppEntityVisualState) -> some View {
        self
    }

    /// Associates the view with the entity of the given type and identifier, in the given state.
    nonisolated public func appEntity<Entity: AppEntity>(
        entityType: Entity.Type, identifier: Entity.ID, state: AppEntityVisualState
    ) -> some View { self }
}
