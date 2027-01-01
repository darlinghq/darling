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
import ObjectiveC
import UIKit

// What AppIntents adds to UIKit: a cross-import overlay, which re-exports AppIntents because the compiler imports it in
// place of AppIntents where a client imports both modules. Nothing in Darling looks for the entities of views: a view
// keeps what it is given. The declarations follow the public documentation, except where marked GUESS. The SDKs of
// macOS and iOS 26 do not have them (https://github.com/cristim/darling/actions/runs/52041648357), so their behavior
// has not been compared with Apple's. The versions for macOS are not Apple's: Darling builds its Mac Catalyst modules
// for macOS.

// The identifier as an object, which a view can hold.
private final class EntityIdentifierBox {
    let identifier: EntityIdentifier

    init(_ identifier: EntityIdentifier) { self.identifier = identifier }
}

// A weak reference as an object: associated objects have no zeroing weak references of their own.
private final class WeakBox {
    weak var object: AnyObject?

    init(_ object: AnyObject) { self.object = object }
}

// The addresses under which a view holds its boxes. They are used for as long as the program runs.
private let identifierKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))
private let dataSourceKey = UnsafeRawPointer(UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1))

@available(iOS 18.4, macCatalyst 18.4, tvOS 18.4, macOS 15.4, *)
extension UIView {
    /// The entity that the view shows, or nil for none.
    @MainActor @preconcurrency
    public var appEntityIdentifier: EntityIdentifier? {
        get { (objc_getAssociatedObject(self, identifierKey) as? EntityIdentifierBox)?.identifier }
        set {
            objc_setAssociatedObject(self, identifierKey, newValue.map { EntityIdentifierBox($0) },
                                     .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
        }
    }

    /// Makes the view show the given entity, or none.
    // GUESS: the version, and that this sets the identifier. The method is not public API; only its name and type are
    // known, from the symbols applications import.
    @MainActor @preconcurrency
    public func setRepresentedAppEntity(_ entity: (any AppEntity)?) {
        appEntityIdentifier = entity.map { Self.identifier(of: $0) }
    }

    private static func identifier<Entity>(of entity: Entity) -> EntityIdentifier where Entity: AppEntity {
        EntityIdentifier(for: entity)
    }
}

/// Tells which entities the items of a collection view show.
@available(iOS 18.4, macCatalyst 18.4, tvOS 18.4, macOS 15.4, *)
@MainActor
public protocol UICollectionViewAppIntentsDataSource: AnyObject {
    /// The entity that the item shows, or nil for none.
    func collectionView(_ collectionView: UICollectionView,
                        appEntityIdentifierForItemAt indexPath: IndexPath) -> EntityIdentifier?
}

/// Tells which entities the rows of a table view show.
@available(iOS 18.4, macCatalyst 18.4, tvOS 18.4, macOS 15.4, *)
@MainActor
public protocol UITableViewAppIntentsDataSource: AnyObject {
    /// The entity that the row shows, or nil for none.
    func tableView(_ tableView: UITableView, appEntityIdentifierForRowAt indexPath: IndexPath) -> EntityIdentifier?
}

private func keptDataSource(of view: UIView) -> AnyObject? {
    (objc_getAssociatedObject(view, dataSourceKey) as? WeakBox)?.object
}

private func keepDataSource(_ object: AnyObject?, of view: UIView) {
    objc_setAssociatedObject(view, dataSourceKey, object.map { WeakBox($0) }, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

@available(iOS 18.4, macCatalyst 18.4, tvOS 18.4, macOS 15.4, *)
extension UICollectionView {
    /// The object that knows the entities of the items. The view does not keep it alive.
    @MainActor @preconcurrency
    public weak var appIntentsDataSource: (any UICollectionViewAppIntentsDataSource)? {
        get { keptDataSource(of: self) as? any UICollectionViewAppIntentsDataSource }
        set { keepDataSource(newValue, of: self) }
    }
}

@available(iOS 18.4, macCatalyst 18.4, tvOS 18.4, macOS 15.4, *)
extension UITableView {
    /// The object that knows the entities of the rows. The view does not keep it alive.
    @MainActor @preconcurrency
    public weak var appIntentsDataSource: (any UITableViewAppIntentsDataSource)? {
        get { keptDataSource(of: self) as? any UITableViewAppIntentsDataSource }
        set { keepDataSource(newValue, of: self) }
    }
}
