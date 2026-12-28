// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks the parts of JetUI that use JetEngine. Built like jetui_layout.swift.
import AppKit
import Foundation
import JetEngine
import JetUI

var checks = 0, failures = 0
func check(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}

final class Shelves: DiffableDataPresenter {
    var names = ["one", "two"]
    var contentDidChange: (() -> Void)?

    func content() -> [(section: DiffableLens<String>, items: [DiffableLens<Int>])] {
        [(DiffableLens(value: "shelf", id: "shelf"),
          names.indices.map { DiffableLens(value: $0, id: names[$0]) })]
    }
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
