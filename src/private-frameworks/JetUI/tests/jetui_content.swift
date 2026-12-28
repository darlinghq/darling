// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks the parts of JetUI that use JetEngine. Built like jetui_layout.swift.
import AppKit
import Foundation
import JetEngine
import JetUI

// Unbuffered, so that a crash does not swallow the checks before it.
setvbuf(stdout, nil, _IONBF, 0)
var checks = 0, failures = 0
func check(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}

final class Shelves: DiffableDataPresenter {
    var names = ["one", "two"]
    var first = 0
    var contentDidChange: (() -> Void)?

    func content() -> [(section: DiffableLens<String>, items: [DiffableLens<Int>])] {
        [(DiffableLens(value: "shelf", id: "shelf"),
          names.indices.map { DiffableLens(value: first + $0, id: names[$0]) })]
    }
}

final class Counted: NSCollectionView {
    var reloads = 0
    override func reloadData() {
        reloads += 1
        super.reloadData()
    }
}

// Has only the two types: the requirements are ours, so a conformer in an app has neither.
final class Silent: DiffableDataPresenter {
    typealias Section = String
    typealias Item = Int
}

func run() {
    let presenter = Shelves()
    let collection = NSCollectionView(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    var asked: [Int] = []
    let state = DiffableDataStatePresenter(dataPresenter: presenter,
                                           stateStore: TransientStateStore<AnyHashable>(isConcurrent: false))
    let content = CollectionContent(state, collectionView: collection) { item, _, _, _ in
        asked.append(item.value)
        return NSCollectionViewItem()
    }
    check("content shown", content.snapshot().numberOfSections == 1 && content.snapshot().numberOfItems == 2)
    check("item by path", content.item(for: IndexPath(item: 1, section: 0))?.value == 1
        && content.item(for: IndexPath(item: 2, section: 0)) == nil)
    _ = collection.dataSource?.collectionView(collection, itemForRepresentedObjectAt: IndexPath(item: 1, section: 0))
    check("cell provider", asked == [1])
    content.animatePresenterChanges = false
    presenter.names.append("three")
    presenter.contentDidChange?()
    check("content follows the presenter", content.snapshot().numberOfItems == 3)

    let store = TransientStateStore<AnyHashable>(isConcurrent: false)
    let silent = CollectionContent(DiffableDataStatePresenter(dataPresenter: Silent(), stateStore: store),
                                   collectionView: NSCollectionView(frame: .zero)) { _, _, _, _ in
        NSCollectionViewItem()
    }
    check("presenter without requirements", silent.snapshot().numberOfItems == 0)

    presenter.names = ["one", "one", "two"]
    presenter.contentDidChange?()
    check("repeated ids dropped", content.snapshot().numberOfItems == 2)

    // The same list again: applying it would reload the cells, and a provider that reports a change on every
    // update would never stop.
    let same = Shelves()
    let counted = Counted(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    let kept = CollectionContent(DiffableDataStatePresenter(dataPresenter: same, stateStore: store),
                                 collectionView: counted) { _, _, _, _ in NSCollectionViewItem() }
    kept.animatePresenterChanges = false
    let reloads = counted.reloads
    same.first = 10
    same.contentDidChange?()
    let applied = kept.snapshot().itemIdentifiers.first?.value
    print("SY diag reloads \(reloads) \(counted.reloads) applied value \(applied ?? -1)")
    check("an unchanged list is not applied again", counted.reloads == reloads && applied == 0)
    check("its items carry the new values", kept.item(for: IndexPath(item: 0, section: 0))?.value == 10)

    let other = Shelves()
    let otherView = NSCollectionView(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    let nested = CollectionContent(DiffableDataStatePresenter(dataPresenter: other, stateStore: store),
                                   collectionView: otherView) { _, _, _, _ in
        if other.names.count == 2 {
            other.names.append("late")
            other.contentDidChange?()
        }
        return NSCollectionViewItem()
    }
    // An animated change to a view that is in no window does not show in the snapshot.
    nested.animatePresenterChanges = false
    _ = otherView.dataSource?.collectionView(otherView, itemForRepresentedObjectAt: IndexPath(item: 0, section: 0))
    check("change from the cell provider waits", nested.snapshot().numberOfItems == 2)
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.5))
    check("and then applies", nested.snapshot().numberOfItems == 3)

    let loading = JULoadingViewController(label: "page", presentationContext: .placeholder, pageRenderMetrics: nil)
    let parts = loading.view.subviews
    check("loading view", parts.contains { $0 is NSProgressIndicator }
        && parts.contains { ($0 as? NSTextField)?.stringValue == "page" })
    loading.viewWillDisappear()
    _ = ViewWillDisappearReason.inferred(for: loading)
    loading.view.setAutomationSemantics(.page(name: "page", id: nil))
}

MainActor.assumeIsolated { run() }
print("SY checks \(checks) failures \(failures)")
exit(failures == 0 ? 0 : 1)
