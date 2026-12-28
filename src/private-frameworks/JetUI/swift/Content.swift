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
    private var providing = false
    // A change held back until the update ends: true if only the cell provider sent one.
    private var waiting: Bool?
    private weak var collection: NSCollectionView?
    private var toldOfRepeats = false
    private var applied: (sections: [DiffableLens<A>], items: [[DiffableLens<B>]])?
    // Items are equal by identifier, so these carry the values of the latest content.
    private var latest = Set<DiffableLens<B>>()

    public init<Presenter: DiffableDataPresenter>(
        _ presenter: DiffableDataStatePresenter<Presenter>, collectionView: NSCollectionView,
        cellProvider: @escaping (DiffableLens<B>, IndexPath, StateLens<Never>, NSCollectionView)
            -> NSCollectionViewItem
    ) where Presenter.Section == A, Presenter.Item == B {
        // The data source is made before self can be captured, so the provider reaches self through this.
        weak var owner: CollectionContent?
        dataSource = NSCollectionViewDiffableDataSource(collectionView: collectionView) { view, indexPath, item in
            let outer = (busy: owner?.busy ?? false, providing: owner?.providing ?? false)
            owner?.busy = true
            owner?.providing = true
            defer {
                owner?.busy = outer.busy
                owner?.providing = outer.providing
            }
            return cellProvider(owner?.current(item) ?? item, indexPath, presenter.lens(for: AnyHashable(item)), view)
        }
        owner = self
        collection = collectionView
        content = { presenter.dataPresenter.content() }
        presenter.dataPresenter.contentDidChange = { [weak self] in self?.changed() }
        show(animated: false, fromProvider: false)
    }

    private func changed() { changed(fromProvider: providing) }

    private func changed(fromProvider: Bool) {
        guard busy else { return show(animated: animatePresenterChanges, fromProvider: fromProvider) }
        if let waiting {
            self.waiting = waiting && fromProvider
            return
        }
        waiting = fromProvider
        DispatchQueue.main.async { [weak self] in
            guard let self, let fromProvider = self.waiting else { return }
            self.waiting = nil
            self.changed(fromProvider: fromProvider)
        }
    }

    private func show(animated: Bool, fromProvider: Bool) {
        busy = true
        defer { busy = false }
        var snapshot = NSDiffableDataSourceSnapshot<DiffableLens<A>, DiffableLens<B>>()
        var sections = Set<DiffableLens<A>>(), items = Set<DiffableLens<B>>(), repeated = false
        var order: [DiffableLens<A>] = [], rows: [[DiffableLens<B>]] = []
        for part in content() {
            if sections.insert(part.section).inserted {
                snapshot.appendSections([part.section])
            } else {
                repeated = true
            }
            let new = part.items.filter { items.insert($0).inserted }
            repeated = repeated || new.count != part.items.count
            snapshot.appendItems(new, toSection: part.section)
            order.append(part.section)
            rows.append(new)
        }
        if repeated && !toldOfRepeats {
            toldOfRepeats = true
            NSLog("JetUI: a collection's content has repeated identifiers; the repeats are left out")
        }
        latest = items
        let same = applied.map { $0.sections == order && $0.items == rows } ?? false
        // A provider that reports a change for every cell would otherwise reload the same list without end.
        if same && fromProvider { return }
        applied = (order, rows)
        dataSource.apply(snapshot, animatingDifferences: animated)
        // macOS keeps the cells of items it already has, though their values may be new.
        if same { collection?.reloadData() }
    }

    private func current(_ item: DiffableLens<B>) -> DiffableLens<B> {
        latest.firstIndex(of: item).map { latest[$0] } ?? item
    }

    public func item(for indexPath: IndexPath) -> DiffableLens<B>? {
        dataSource.itemIdentifier(for: indexPath).map(current)
    }

    public func snapshot() -> NSDiffableDataSourceSnapshot<DiffableLens<A>, DiffableLens<B>> {
        dataSource.snapshot()
    }
}
