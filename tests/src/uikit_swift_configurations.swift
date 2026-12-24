// Copyright (C) 2026 Lubos Dolezel
//
// The Swift-only value types of UIKit: diffable snapshots, list and button configurations, traits, menus and
// geometry. Expectations follow Apple's public documentation. No display needed.
//
// Build (guest binary, against a configured build tree): swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch> and -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit), linked with
// -framework UIKit.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line)")
        failures += 1
    }
}

var snapshot = NSDiffableDataSourceSnapshot<String, Int>()
snapshot.appendSections(["a", "b"])
snapshot.appendItems([1, 2], toSection: "a")
snapshot.appendItems([3])
check(snapshot.numberOfSections == 2 && snapshot.numberOfItems == 3)
check(snapshot.sectionIdentifier(containingItem: 3) == "b" && snapshot.indexOfItem(3) == 2)
snapshot.moveItem(3, beforeItem: 1)
check(snapshot.itemIdentifiers == [3, 1, 2])
snapshot.deleteSections(["a"])
check(snapshot.itemIdentifiers.isEmpty && snapshot.sectionIdentifiers == ["b"])

var tree = NSDiffableDataSourceSectionSnapshot<Int>()
tree.append([1, 2])
tree.append([10, 11], to: 1)
check(tree.items == [1, 10, 11, 2] && tree.visibleItems == [1, 2])
tree.expand([1])
check(tree.visibleItems == [1, 10, 11, 2] && tree.level(of: 10) == 1 && tree.parent(of: 11) == 1)
tree.delete([1])
check(tree.items == [2])

var button = UIButton.Configuration.filled()
button.title = "OK"
check(button.title == "OK" && button != UIButton.Configuration.filled())

var content = UIListContentConfiguration.cell()
content.text = "row"
check(content.text == "row" && content != UIListContentConfiguration.cell())

check(UIListSeparatorConfiguration(listAppearance: .plain).bottomSeparatorVisibility == .automatic)
check(UICollectionLayoutListConfiguration(appearance: .insetGrouped).headerMode == .none)

check(UITextDirection.layout(.left).rawValue == UITextLayoutDirection.left.rawValue)
check(UIEdgeInsets(top: 1, left: 2, bottom: 3, right: 4) == UIEdgeInsets(top: 1, left: 2, bottom: 3, right: 4))
check(UILayoutPriority.required - UILayoutPriority.defaultHigh == 250)

let action = UIAction(title: "t", attributes: .disabled) { _ in }
check(action.title == "t" && action.attributes == .disabled)
check(UIMenu(title: "m", children: [action]).children.count == 1)
// The initializer with defaults for every argument but the children.
let inline = UIMenu(title: "i", options: .displayInline, children: [action])
check(inline.title == "i" && inline.options == .displayInline && inline.children.count == 1 && inline.image == nil)
let full = UIMenu(title: "f", image: nil, identifier: UIMenu.Identifier("test.menu"), options: [], children: [])
check(full.identifier.rawValue == "test.menu" && full.children.isEmpty)
check(UIMenu(children: [action]).title.isEmpty)

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
