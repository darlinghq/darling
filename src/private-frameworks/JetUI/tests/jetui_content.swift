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

final class Cell: NSCollectionViewItem {
    var value = -1
    override func loadView() { view = NSView(frame: NSRect(x: 0, y: 0, width: 100, height: 40)) }
}

@MainActor func shown() -> (NSWindow, NSCollectionView) {
    let frame = NSRect(x: 0, y: 0, width: 400, height: 300)
    let window = NSWindow(contentRect: frame, styleMask: [.titled], backing: .buffered, defer: false)
    let view = NSCollectionView(frame: frame)
    let layout = NSCollectionViewFlowLayout()
    layout.itemSize = NSSize(width: 100, height: 40)
    view.collectionViewLayout = layout
    window.contentView = view
    window.orderFront(nil)
    return (window, view)
}

@MainActor func settle(_ view: NSCollectionView) {
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.5))
    view.layoutSubtreeIfNeeded()
}

// Has only the two types: the requirements are ours, so a conformer in an app has neither.
final class Silent: DiffableDataPresenter {
    typealias Section = String
    typealias Item = Int
}

@MainActor func run() {
    _ = NSApplication.shared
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

    // In a window, so that there are visible cells.
    let same = Shelves()
    let (window, view) = shown()
    let kept = CollectionContent(DiffableDataStatePresenter(dataPresenter: same, stateStore: store),
                                 collectionView: view) { item, _, _, _ in
        let cell = Cell()
        cell.value = item.value
        return cell
    }
    kept.animatePresenterChanges = false
    let first = IndexPath(item: 0, section: 0)
    settle(view)
    check("visible cell", (view.item(at: first) as? Cell)?.value == 0)
    same.first = 10
    same.contentDidChange?()
    settle(view)
    check("a new value under the same id reaches the visible cell", (view.item(at: first) as? Cell)?.value == 10)
    check("its items carry the new values", kept.item(for: first)?.value == 10)

    // A provider that reports a change for every cell it makes must not keep the list reloading.
    let loud = Shelves()
    let (loudWindow, loudView) = shown()
    var made = 0
    let noisy = CollectionContent(DiffableDataStatePresenter(dataPresenter: loud, stateStore: store),
                                  collectionView: loudView) { _, _, _, _ in
        made += 1
        loud.contentDidChange?()
        return Cell()
    }
    noisy.animatePresenterChanges = false
    settle(loudView)
    settle(loudView)
    print("SY diag cells made \(made)")
    check("a change from the provider does not reload without end", made > 0 && made < 10)
    withExtendedLifetime((window, loudWindow, kept, noisy)) {}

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
