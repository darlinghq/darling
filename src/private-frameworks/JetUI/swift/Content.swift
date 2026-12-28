// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetEngine

// The app's imports name no requirement of this protocol; these two are our own.
public protocol DiffableDataPresenter: AnyObject {
    associatedtype Section
    associatedtype Item

    // What to show now.
    func content() -> [(section: DiffableLens<Section>, items: [DiffableLens<Item>])]
    // Set by whatever shows the content, to be called after it changed.
    var contentDidChange: (() -> Void)? { get set }
}

// A presenter together with the store that keeps the state of each of its items.
open class DiffableDataStatePresenter<A: DiffableDataPresenter> {
    final let dataPresenter: A
    private final let place: (AnyHashable) -> StateLens<Never>

    public init<Store: StateStore>(dataPresenter: A, stateStore: Store) where Store.PathComponent == AnyHashable {
        self.dataPresenter = dataPresenter
        place = { StateLens(contentsOf: StatePath(component: $0), in: stateStore) }
    }

    final func lens(for item: AnyHashable) -> StateLens<Never> { place(item) }
}

// Shows a presenter's content in a collection view.
public final class CollectionContent<A, B> {
    public var animatePresenterChanges = true
    private let dataSource: NSCollectionViewDiffableDataSource<DiffableLens<A>, DiffableLens<B>>
    private var content: () -> [(section: DiffableLens<A>, items: [DiffableLens<B>])] = { [] }

    public init<Presenter: DiffableDataPresenter>(
        _ presenter: DiffableDataStatePresenter<Presenter>, collectionView: NSCollectionView,
        cellProvider: @escaping (DiffableLens<B>, IndexPath, StateLens<Never>, NSCollectionView)
            -> NSCollectionViewItem
    ) where Presenter.Section == A, Presenter.Item == B {
        dataSource = NSCollectionViewDiffableDataSource(collectionView: collectionView) { view, indexPath, item in
            cellProvider(item, indexPath, presenter.lens(for: AnyHashable(item)), view)
        }
        content = { presenter.dataPresenter.content() }
        presenter.dataPresenter.contentDidChange = { [weak self] in
            guard let self else { return }
            self.show(animated: self.animatePresenterChanges)
        }
        show(animated: false)
    }

    private func show(animated: Bool) {
        var snapshot = NSDiffableDataSourceSnapshot<DiffableLens<A>, DiffableLens<B>>()
        for part in content() {
            snapshot.appendSections([part.section])
            snapshot.appendItems(part.items, toSection: part.section)
        }
        dataSource.apply(snapshot, animatingDifferences: animated)
    }

    public func item(for indexPath: IndexPath) -> DiffableLens<B>? {
        dataSource.itemIdentifier(for: indexPath)
    }

    public func snapshot() -> NSDiffableDataSourceSnapshot<DiffableLens<A>, DiffableLens<B>> {
        dataSource.snapshot()
    }
}
