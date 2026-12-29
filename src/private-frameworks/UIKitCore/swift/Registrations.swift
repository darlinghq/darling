// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Cell and supplementary view registrations of collection views.

import Foundation
import ObjectiveC

private var registeredKey: UInt8 = 0

private final class _UIRegistrationToken {
    let identifier = UUID().uuidString
}

extension UICollectionView {
    public struct CellRegistration<Cell: UICollectionViewCell, Item> {
        public typealias Handler = (_ cell: Cell, _ indexPath: IndexPath, _ itemIdentifier: Item) -> Void

        fileprivate let token = _UIRegistrationToken()
        fileprivate let handler: Handler

        public init(handler: @escaping Handler) {
            self.handler = handler
        }
    }

    public struct SupplementaryRegistration<Supplementary: UICollectionReusableView> {
        public typealias Handler = (_ supplementaryView: Supplementary, _ elementKind: String, _ indexPath: IndexPath) -> Void

        fileprivate let token = _UIRegistrationToken()
        fileprivate let elementKind: String
        fileprivate let handler: Handler

        public init(elementKind: String, handler: @escaping Handler) {
            self.elementKind = elementKind
            self.handler = handler
        }
    }

    private func registerOnce(_ identifier: String, _ register: () -> Void) {
        var known = _associated(&registeredKey, Set<String>.self) ?? []
        if known.insert(identifier).inserted {
            register()
            _associate(&registeredKey, known)
        }
    }

    public func dequeueConfiguredReusableCell<Cell: UICollectionViewCell, Item>(
        using registration: CellRegistration<Cell, Item>, for indexPath: IndexPath, item: Item?) -> Cell {
        let identifier = registration.token.identifier
        registerOnce(identifier) { register(Cell.self, forCellWithReuseIdentifier: identifier) }
        guard let cell = dequeueReusableCell(withReuseIdentifier: identifier, for: indexPath) as? Cell else {
            preconditionFailure("The dequeued cell has an unexpected class")
        }
        if let item = item {
            registration.handler(cell, indexPath, item)
        }
        return cell
    }

    public func dequeueConfiguredReusableSupplementary<Supplementary: UICollectionReusableView>(
        using registration: SupplementaryRegistration<Supplementary>, for indexPath: IndexPath) -> Supplementary {
        let identifier = registration.token.identifier
        let kind = registration.elementKind
        registerOnce(identifier) {
            register(Supplementary.self, forSupplementaryViewOfKind: kind, withReuseIdentifier: identifier)
        }
        guard let view = dequeueReusableSupplementaryView(ofKind: kind, withReuseIdentifier: identifier,
                                                          for: indexPath) as? Supplementary else {
            preconditionFailure("The dequeued view has an unexpected class")
        }
        registration.handler(view, kind, indexPath)
        return view
    }
}
