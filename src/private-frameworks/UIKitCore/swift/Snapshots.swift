// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Diffable data source snapshots and section snapshots.

import Foundation

public struct NSDiffableDataSourceSnapshot<SectionIdentifierType: Hashable & Sendable,
                                           ItemIdentifierType: Hashable & Sendable>: @unchecked Sendable {
    private var sections: [SectionIdentifierType] = []
    private var items: [SectionIdentifierType: [ItemIdentifierType]] = [:]
    public private(set) var reloadedSectionIdentifiers: [SectionIdentifierType] = []
    public private(set) var reloadedItemIdentifiers: [ItemIdentifierType] = []
    public private(set) var reconfiguredItemIdentifiers: [ItemIdentifierType] = []

    public init() {}

    public var numberOfItems: Int { return sections.reduce(0) { $0 + (items[$1]?.count ?? 0) } }
    public var numberOfSections: Int { return sections.count }
    public var sectionIdentifiers: [SectionIdentifierType] { return sections }
    public var itemIdentifiers: [ItemIdentifierType] { return sections.flatMap { items[$0] ?? [] } }

    public func numberOfItems(inSection identifier: SectionIdentifierType) -> Int {
        return items[identifier]?.count ?? 0
    }

    public func itemIdentifiers(inSection identifier: SectionIdentifierType) -> [ItemIdentifierType] {
        return items[identifier] ?? []
    }

    public func sectionIdentifier(containingItem identifier: ItemIdentifierType) -> SectionIdentifierType? {
        return sections.first { items[$0]?.contains(identifier) == true }
    }

    public func indexOfItem(_ identifier: ItemIdentifierType) -> Int? {
        return itemIdentifiers.firstIndex(of: identifier)
    }

    public func indexOfSection(_ identifier: SectionIdentifierType) -> Int? {
        return sections.firstIndex(of: identifier)
    }

    private func require(_ condition: Bool, _ message: String) {
        precondition(condition, message)
    }

    private func location(of item: ItemIdentifierType) -> (SectionIdentifierType, Int) {
        for section in sections {
            if let index = items[section]?.firstIndex(of: item) {
                return (section, index)
            }
        }
        preconditionFailure("The item identifier is not in the snapshot")
    }

    private func checkUnique(_ identifiers: [ItemIdentifierType]) {
        var seen = Set(itemIdentifiers)
        for identifier in identifiers {
            require(seen.insert(identifier).inserted, "Item identifiers must be unique")
        }
    }

    public mutating func appendItems(_ identifiers: [ItemIdentifierType], toSection sectionIdentifier: SectionIdentifierType? = nil) {
        guard let section = sectionIdentifier ?? sections.last else {
            preconditionFailure("There is no section to append to")
        }
        require(items[section] != nil, "The section identifier is not in the snapshot")
        checkUnique(identifiers)
        items[section]!.append(contentsOf: identifiers)
    }

    public mutating func insertItems(_ identifiers: [ItemIdentifierType], beforeItem beforeIdentifier: ItemIdentifierType) {
        checkUnique(identifiers)
        let (section, index) = location(of: beforeIdentifier)
        items[section]!.insert(contentsOf: identifiers, at: index)
    }

    public mutating func insertItems(_ identifiers: [ItemIdentifierType], afterItem afterIdentifier: ItemIdentifierType) {
        checkUnique(identifiers)
        let (section, index) = location(of: afterIdentifier)
        items[section]!.insert(contentsOf: identifiers, at: index + 1)
    }

    public mutating func deleteItems(_ identifiers: [ItemIdentifierType]) {
        let doomed = Set(identifiers)
        for section in sections {
            items[section]!.removeAll { doomed.contains($0) }
        }
    }

    public mutating func deleteAllItems() {
        sections = []
        items = [:]
    }

    public mutating func moveItem(_ identifier: ItemIdentifierType, beforeItem toIdentifier: ItemIdentifierType) {
        let (from, index) = location(of: identifier)
        items[from]!.remove(at: index)
        let (section, target) = location(of: toIdentifier)
        items[section]!.insert(identifier, at: target)
    }

    public mutating func moveItem(_ identifier: ItemIdentifierType, afterItem toIdentifier: ItemIdentifierType) {
        let (from, index) = location(of: identifier)
        items[from]!.remove(at: index)
        let (section, target) = location(of: toIdentifier)
        items[section]!.insert(identifier, at: target + 1)
    }

    public mutating func reloadItems(_ identifiers: [ItemIdentifierType]) {
        identifiers.forEach { _ = location(of: $0) }
        reloadedItemIdentifiers += identifiers
    }

    public mutating func reconfigureItems(_ identifiers: [ItemIdentifierType]) {
        identifiers.forEach { _ = location(of: $0) }
        reconfiguredItemIdentifiers += identifiers
    }

    public mutating func appendSections(_ identifiers: [SectionIdentifierType]) {
        for identifier in identifiers {
            require(items[identifier] == nil, "Section identifiers must be unique")
            items[identifier] = []
            sections.append(identifier)
        }
    }

    private mutating func insert(sections identifiers: [SectionIdentifierType], at index: Int) {
        for identifier in identifiers {
            require(items[identifier] == nil, "Section identifiers must be unique")
            items[identifier] = []
        }
        sections.insert(contentsOf: identifiers, at: index)
    }

    public mutating func insertSections(_ identifiers: [SectionIdentifierType], beforeSection toIdentifier: SectionIdentifierType) {
        require(items[toIdentifier] != nil, "The section identifier is not in the snapshot")
        insert(sections: identifiers, at: sections.firstIndex(of: toIdentifier)!)
    }

    public mutating func insertSections(_ identifiers: [SectionIdentifierType], afterSection toIdentifier: SectionIdentifierType) {
        require(items[toIdentifier] != nil, "The section identifier is not in the snapshot")
        insert(sections: identifiers, at: sections.firstIndex(of: toIdentifier)! + 1)
    }

    public mutating func deleteSections(_ identifiers: [SectionIdentifierType]) {
        for identifier in identifiers {
            items[identifier] = nil
            sections.removeAll { $0 == identifier }
        }
    }

    public mutating func moveSection(_ identifier: SectionIdentifierType, beforeSection toIdentifier: SectionIdentifierType) {
        require(items[identifier] != nil && items[toIdentifier] != nil, "The section identifier is not in the snapshot")
        sections.removeAll { $0 == identifier }
        sections.insert(identifier, at: sections.firstIndex(of: toIdentifier)!)
    }

    public mutating func moveSection(_ identifier: SectionIdentifierType, afterSection toIdentifier: SectionIdentifierType) {
        require(items[identifier] != nil && items[toIdentifier] != nil, "The section identifier is not in the snapshot")
        sections.removeAll { $0 == identifier }
        sections.insert(identifier, at: sections.firstIndex(of: toIdentifier)! + 1)
    }

    public mutating func reloadSections(_ identifiers: [SectionIdentifierType]) {
        identifiers.forEach { require(items[$0] != nil, "The section identifier is not in the snapshot") }
        reloadedSectionIdentifiers += identifiers
    }
}

extension NSDiffableDataSourceSnapshot: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSDiffableDataSourceSnapshotReference {
        let object = NSDiffableDataSourceSnapshotReference()
        object.appendSections(withIdentifiers: sections.map { $0 as AnyObject })
        for section in sections {
            object.appendItems(withIdentifiers: (items[section] ?? []).map { $0 as AnyObject },
                               intoSectionWithIdentifier: section as AnyObject)
        }
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: NSDiffableDataSourceSnapshotReference,
                                                  result: inout NSDiffableDataSourceSnapshot?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: NSDiffableDataSourceSnapshotReference,
                                                          result: inout NSDiffableDataSourceSnapshot?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(input)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(
        _ snapshot: NSDiffableDataSourceSnapshotReference?) -> NSDiffableDataSourceSnapshot {
        var result = NSDiffableDataSourceSnapshot()
        for section in snapshot?.sectionIdentifiers ?? [] {
            guard let identifier = section as? SectionIdentifierType else {
                continue
            }
            result.appendSections([identifier])
            result.appendItems(snapshot!.itemIdentifiersInSection(withIdentifier: section).compactMap { $0 as? ItemIdentifierType },
                               toSection: identifier)
        }
        return result
    }
}

public struct NSDiffableDataSourceSectionSnapshot<ItemIdentifierType: Hashable & Sendable>: @unchecked Sendable {
    private var roots: [ItemIdentifierType] = []
    private var children: [ItemIdentifierType: [ItemIdentifierType]] = [:]
    private var parents: [ItemIdentifierType: ItemIdentifierType] = [:]
    private var members: Set<ItemIdentifierType> = []
    private var expanded: Set<ItemIdentifierType> = []

    public init() {}
    public init(_ snapshot: NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>) { self = snapshot }

    private func walk(_ item: ItemIdentifierType, visibleOnly: Bool, into result: inout [ItemIdentifierType]) {
        result.append(item)
        if !visibleOnly || expanded.contains(item) {
            for child in children[item] ?? [] {
                walk(child, visibleOnly: visibleOnly, into: &result)
            }
        }
    }

    public var items: [ItemIdentifierType] {
        var result: [ItemIdentifierType] = []
        roots.forEach { walk($0, visibleOnly: false, into: &result) }
        return result
    }
    public var rootItems: [ItemIdentifierType] { return roots }
    public var visibleItems: [ItemIdentifierType] {
        var result: [ItemIdentifierType] = []
        roots.forEach { walk($0, visibleOnly: true, into: &result) }
        return result
    }
    public var expandedItems: [ItemIdentifierType] { return items.filter { expanded.contains($0) } }

    private func siblings(of parent: ItemIdentifierType?) -> [ItemIdentifierType] {
        return parent.map { children[$0] ?? [] } ?? roots
    }

    private mutating func setSiblings(_ list: [ItemIdentifierType], of parent: ItemIdentifierType?) {
        if let parent = parent {
            children[parent] = list
        } else {
            roots = list
        }
    }

    private mutating func add(_ items: [ItemIdentifierType], to parent: ItemIdentifierType?, at index: Int) {
        for item in items {
            precondition(members.insert(item).inserted, "Item identifiers must be unique")
            parents[item] = parent
        }
        var list = siblings(of: parent)
        list.insert(contentsOf: items, at: index)
        setSiblings(list, of: parent)
    }

    public mutating func append(_ items: [ItemIdentifierType], to parent: ItemIdentifierType? = nil) {
        if let parent = parent {
            precondition(members.contains(parent), "The parent item is not in the snapshot")
        }
        add(items, to: parent, at: siblings(of: parent).count)
    }

    public mutating func insert(_ items: [ItemIdentifierType], before item: ItemIdentifierType) {
        let parent = parents[item]
        add(items, to: parent, at: siblings(of: parent).firstIndex(of: item)!)
    }

    public mutating func insert(_ items: [ItemIdentifierType], after item: ItemIdentifierType) {
        let parent = parents[item]
        add(items, to: parent, at: siblings(of: parent).firstIndex(of: item)! + 1)
    }

    public mutating func delete(_ items: [ItemIdentifierType]) {
        for item in items where members.contains(item) {
            delete(children[item] ?? [])
            var list = siblings(of: parents[item])
            list.removeAll { $0 == item }
            setSiblings(list, of: parents[item])
            children[item] = nil
            parents[item] = nil
            members.remove(item)
            expanded.remove(item)
        }
    }

    public mutating func deleteAll() { self = NSDiffableDataSourceSectionSnapshot() }
    public mutating func expand(_ items: [ItemIdentifierType]) { expanded.formUnion(items) }
    public mutating func collapse(_ items: [ItemIdentifierType]) { expanded.subtract(items) }

    private mutating func graft(_ snapshot: NSDiffableDataSourceSectionSnapshot, under parent: ItemIdentifierType?, at index: Int) {
        add(snapshot.roots, to: parent, at: index)
        var pending = snapshot.roots
        while let item = pending.popLast() {
            let below = snapshot.children[item] ?? []
            add(below, to: item, at: 0)
            pending += below
        }
        expanded.formUnion(snapshot.expanded)
    }

    public mutating func replace(childrenOf parent: ItemIdentifierType, using snapshot: NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>) {
        delete(children[parent] ?? [])
        graft(snapshot, under: parent, at: 0)
    }

    public mutating func insert(_ snapshot: NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>, before item: ItemIdentifierType) {
        let parent = parents[item]
        graft(snapshot, under: parent, at: siblings(of: parent).firstIndex(of: item)!)
    }

    public mutating func insert(_ snapshot: NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>, after item: ItemIdentifierType) {
        let parent = parents[item]
        graft(snapshot, under: parent, at: siblings(of: parent).firstIndex(of: item)! + 1)
    }

    public func isExpanded(_ item: ItemIdentifierType) -> Bool { return expanded.contains(item) }
    public func isVisible(_ item: ItemIdentifierType) -> Bool { return visibleItems.contains(item) }
    public func contains(_ item: ItemIdentifierType) -> Bool { return members.contains(item) }
    public func level(of item: ItemIdentifierType) -> Int {
        var level = 0
        var current = item
        while let parent = parents[current] {
            level += 1
            current = parent
        }
        return level
    }
    public func index(of item: ItemIdentifierType) -> Int? { return items.firstIndex(of: item) }
    public func parent(of child: ItemIdentifierType) -> ItemIdentifierType? { return parents[child] }

    public func snapshot(of parent: ItemIdentifierType, includingParent: Bool = false) -> NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> {
        var result = NSDiffableDataSourceSectionSnapshot()
        let top = includingParent ? [parent] : children[parent] ?? []
        result.append(top)
        var pending = top
        while let item = pending.popLast() {
            let below = children[item] ?? []
            result.append(below, to: item)
            pending += below
        }
        result.expanded = expanded.intersection(result.members)
        return result
    }

    public func visualDescription() -> String {
        return items.map { String(repeating: "  ", count: level(of: $0)) + "\($0)" }.joined(separator: "\n")
    }
}

extension NSDiffableDataSourceSectionSnapshot: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSDiffableDataSourceSectionSnapshotReference {
        return NSDiffableDataSourceSectionSnapshotReference(value: _UIBox(self))
    }

    public static func _forceBridgeFromObjectiveC(_ input: NSDiffableDataSourceSectionSnapshotReference,
                                                  result: inout NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: NSDiffableDataSourceSectionSnapshotReference,
                                                          result: inout NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>?) -> Bool {
        result = (input.value as? _UIBox<NSDiffableDataSourceSectionSnapshot>)?.value
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(
        _ snapshot: NSDiffableDataSourceSectionSnapshotReference?) -> NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> {
        return (snapshot?.value as? _UIBox<NSDiffableDataSourceSectionSnapshot>)?.value ?? NSDiffableDataSourceSectionSnapshot()
    }
}

public struct NSDiffableDataSourceSectionTransaction<SectionIdentifierType: Hashable & Sendable,
                                                     ItemIdentifierType: Hashable & Sendable>: @unchecked Sendable {
    public let sectionIdentifier: SectionIdentifierType
    public let initialSnapshot: NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>
    public let finalSnapshot: NSDiffableDataSourceSectionSnapshot<ItemIdentifierType>
    public var difference: CollectionDifference<ItemIdentifierType> {
        return finalSnapshot.items.difference(from: initialSnapshot.items)
    }
}

public struct NSDiffableDataSourceTransaction<SectionIdentifierType: Hashable & Sendable,
                                              ItemIdentifierType: Hashable & Sendable>: @unchecked Sendable {
    public let initialSnapshot: NSDiffableDataSourceSnapshot<SectionIdentifierType, ItemIdentifierType>
    public let finalSnapshot: NSDiffableDataSourceSnapshot<SectionIdentifierType, ItemIdentifierType>
    public let sectionTransactions: [NSDiffableDataSourceSectionTransaction<SectionIdentifierType, ItemIdentifierType>]
    public var difference: CollectionDifference<ItemIdentifierType> {
        return finalSnapshot.itemIdentifiers.difference(from: initialSnapshot.itemIdentifiers)
    }
}
