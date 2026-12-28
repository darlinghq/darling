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

extension DiffableDataPresenter {
    public func content() -> [(section: DiffableLens<Section>, items: [DiffableLens<Item>])] { [] }
    public var contentDidChange: (() -> Void)? {
        get { nil }
        set {}
    }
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
    private var busy = false
    private var waiting = false
    private var toldOfRepeats = false

    public init<Presenter: DiffableDataPresenter>(
        _ presenter: DiffableDataStatePresenter<Presenter>, collectionView: NSCollectionView,
        cellProvider: @escaping (DiffableLens<B>, IndexPath, StateLens<Never>, NSCollectionView)
            -> NSCollectionViewItem
    ) where Presenter.Section == A, Presenter.Item == B {
        // The data source is made before self can be captured, so the provider reaches self through this.
        weak var owner: CollectionContent?
        dataSource = NSCollectionViewDiffableDataSource(collectionView: collectionView) { view, indexPath, item in
            let outer = owner?.busy ?? false
            owner?.busy = true
            defer { owner?.busy = outer }
            return cellProvider(item, indexPath, presenter.lens(for: AnyHashable(item)), view)
        }
        owner = self
        content = { presenter.dataPresenter.content() }
        presenter.dataPresenter.contentDidChange = { [weak self] in self?.changed() }
        show(animated: false)
    }

    private func changed() {
        guard busy else { return show(animated: animatePresenterChanges) }
        guard !waiting else { return }
        waiting = true
        DispatchQueue.main.async { [weak self] in
            self?.waiting = false
            self?.changed()
        }
    }

    private func show(animated: Bool) {
        busy = true
        defer { busy = false }
        var snapshot = NSDiffableDataSourceSnapshot<DiffableLens<A>, DiffableLens<B>>()
        var sections = Set<DiffableLens<A>>(), items = Set<DiffableLens<B>>(), repeated = false
        for part in content() {
            if sections.insert(part.section).inserted {
                snapshot.appendSections([part.section])
            } else {
                repeated = true
            }
            let new = part.items.filter { items.insert($0).inserted }
            repeated = repeated || new.count != part.items.count
            snapshot.appendItems(new, toSection: part.section)
        }
        if repeated && !toldOfRepeats {
            toldOfRepeats = true
            NSLog("JetUI: a collection's content has repeated identifiers; the repeats are left out")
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
