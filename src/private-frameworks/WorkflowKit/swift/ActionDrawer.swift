// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
import Foundation
import ToolKit
import WorkflowKitObjC

public struct DrawerAction: Equatable {
    public enum DrawerInsertableItem {
        case action(WFAction)
    }

    public struct DescriptionItem: Equatable {
        public let title: String?
        public let description: NSAttributedString

        public init(title: String? = nil, description: NSAttributedString) {
            self.title = title
            self.description = description
        }
    }

    public let id: String
    public let title: String
    public let icon: WFIcon?
    public var isFavorite: Bool
    public let needsInternalBadge: Bool
    public let descriptionItems: [DescriptionItem]
    private let backingAction: WFAction?

    public init(
        id: String,
        title: String,
        icon: WFIcon? = nil,
        isFavorite: Bool = false,
        needsInternalBadge: Bool = false,
        descriptionItems: [DescriptionItem] = [],
        action: WFAction? = nil
    ) {
        self.id = id
        self.title = title
        self.icon = icon
        self.isFavorite = isFavorite
        self.needsInternalBadge = needsInternalBadge
        self.descriptionItems = descriptionItems
        self.backingAction = action
    }

    public func itemForInserting(homeID: String? = nil) -> DrawerInsertableItem? {
        _ = homeID
        if let backingAction {
            return .action(backingAction)
        }
        let created = WFAction()
        created.identifier = id
        created.localizedName = title
        return .action(created)
    }

    public static func == (lhs: DrawerAction, rhs: DrawerAction) -> Bool {
        lhs.id == rhs.id
            && lhs.title == rhs.title
            && (lhs.icon as NSObject?) == (rhs.icon as NSObject?)
            && lhs.isFavorite == rhs.isFavorite
            && lhs.needsInternalBadge == rhs.needsInternalBadge
            && lhs.descriptionItems == rhs.descriptionItems
    }
}

public struct DrawerActionSection: Equatable {
    public let id: String
    public let localizedTitle: String?
    public let actions: [DrawerAction]

    public init(id: String, localizedTitle: String? = nil, actions: [DrawerAction] = []) {
        self.id = id
        self.localizedTitle = localizedTitle
        self.actions = actions
    }
}

public struct ActionDrawerActionSearchResult {
    public let action: DrawerAction
    public let titleMatchingRanges: [Range<String.Index>]

    public init(action: DrawerAction, titleMatchingRanges: [Range<String.Index>] = []) {
        self.action = action
        self.titleMatchingRanges = titleMatchingRanges
    }
}

public struct ActionDrawerSearchResults {
    public let actions: [ActionDrawerActionSearchResult]

    public init(actions: [ActionDrawerActionSearchResult] = []) {
        self.actions = actions
    }
}

open class ActionDrawerDataSource: ObservableObject {
    public static let shared = ActionDrawerDataSource()
    public let objectWillChange = ObservableObjectPublisher()

    private let lock = NSLock()
    private var actionsByID = OrderedDictionary<String, DrawerAction>()
    private var categoryActionIDs: [WFContentCategory: [String]] = [:]
    private var appActionIDs: [String: [String]] = [:]
    private var registeredApps: [ContainerDefinition] = []
    private var _categories: [WFContentCategory]
    private var _showsAppleIntelligenceSection: Bool

    open var categories: [WFContentCategory] {
        get {
            lock.lock()
            defer { lock.unlock() }
            return _categories
        }
        set {
            objectWillChange.send()
            lock.lock()
            _categories = newValue
            lock.unlock()
        }
    }

    open var showsAppleIntelligenceSection: Bool {
        get {
            lock.lock()
            defer { lock.unlock() }
            return _showsAppleIntelligenceSection
        }
        set {
            objectWillChange.send()
            lock.lock()
            _showsAppleIntelligenceSection = newValue
            lock.unlock()
        }
    }

    public init(
        categories: [WFContentCategory] = [
            WFContentCategory(rawValue: "Scripting"),
            WFContentCategory(rawValue: "Documents"),
            WFContentCategory(rawValue: "Media"),
            WFContentCategory(rawValue: "Web"),
            WFContentCategory(rawValue: "Sharing"),
            WFContentCategory(rawValue: "Location"),
        ],
        showsAppleIntelligenceSection: Bool = false
    ) {
        self._categories = categories
        self._showsAppleIntelligenceSection = showsAppleIntelligenceSection
    }

    public func register(
        action: DrawerAction,
        category: WFContentCategory? = nil,
        appIdentifier: String? = nil
    ) {
        objectWillChange.send()
        lock.lock()
        actionsByID[action.id] = action
        if let category {
            for key in Array(categoryActionIDs.keys) where key != category {
                categoryActionIDs[key]?.removeAll { $0 == action.id }
            }
            var ids = categoryActionIDs[category] ?? []
            if !ids.contains(action.id) {
                ids.append(action.id)
            }
            categoryActionIDs[category] = ids
        }
        if let appIdentifier {
            for key in Array(appActionIDs.keys) where key != appIdentifier {
                appActionIDs[key]?.removeAll { $0 == action.id }
            }
            var ids = appActionIDs[appIdentifier] ?? []
            if !ids.contains(action.id) {
                ids.append(action.id)
            }
            appActionIDs[appIdentifier] = ids
        }
        lock.unlock()
    }

    public func register(app: ContainerDefinition) {
        objectWillChange.send()
        lock.lock()
        registeredApps.removeAll { $0.containerId == app.containerId }
        registeredApps.append(app)
        lock.unlock()
    }

    fileprivate func snapshotActions() -> [DrawerAction] {
        lock.lock()
        defer { lock.unlock() }
        return actionsByID.values
    }

    fileprivate func snapshotAction(id: String) -> DrawerAction? {
        lock.lock()
        defer { lock.unlock() }
        return actionsByID[id]
    }

    fileprivate func snapshotCategoryActions(_ category: WFContentCategory) -> [DrawerAction] {
        lock.lock()
        defer { lock.unlock() }
        return (categoryActionIDs[category] ?? []).compactMap { actionsByID[$0] }
    }

    fileprivate func snapshotAppActions() -> [String: [DrawerAction]] {
        lock.lock()
        defer { lock.unlock() }
        var result: [String: [DrawerAction]] = [:]
        for (appID, ids) in appActionIDs {
            let resolved = ids.compactMap { actionsByID[$0] }
            if !resolved.isEmpty {
                result[appID] = resolved
            }
        }
        return result
    }

    fileprivate func snapshotApps() -> [ContainerDefinition] {
        lock.lock()
        defer { lock.unlock() }
        return registeredApps
    }
}

private func _wfMatchRanges(in title: String, query: String) -> [Range<String.Index>] {
    let trimmed = query.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmed.isEmpty else { return [] }
    var ranges: [Range<String.Index>] = []
    var searchStart = title.startIndex
    while searchStart < title.endIndex,
          let range = title.range(
              of: trimmed,
              options: [.caseInsensitive, .diacriticInsensitive],
              range: searchStart..<title.endIndex
          ) {
        guard range.upperBound > searchStart else { break }
        ranges.append(range)
        searchStart = range.upperBound
    }
    return ranges
}

private func _wfFilterActions(_ actions: [DrawerAction], query: String?) -> [DrawerAction] {
    guard let query = query?.trimmingCharacters(in: .whitespacesAndNewlines), !query.isEmpty else {
        return actions
    }
    return actions.filter { !_wfMatchRanges(in: $0.title, query: query).isEmpty }
}

extension ActionDrawerDataSource {
    public func appsByName() -> [ContainerDefinition] {
        snapshotApps().sorted {
            let cmp = $0.name.localizedCaseInsensitiveCompare($1.name)
            return cmp != .orderedSame ? cmp == .orderedAscending : $0.containerId < $1.containerId
        }
    }

    public func allAppActions() -> [DrawerActionSection] {
        let grouped = snapshotAppActions()
        return grouped.keys.sorted().compactMap { appID in
            guard let actions = grouped[appID], !actions.isEmpty else { return nil }
            return DrawerActionSection(id: appID, localizedTitle: appID, actions: actions)
        }
    }

    public func searchResults(query: String) -> ActionDrawerSearchResults {
        let trimmed = query.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else {
            return ActionDrawerSearchResults(actions: [])
        }
        let matches = snapshotActions().compactMap { action -> ActionDrawerActionSearchResult? in
            let ranges = _wfMatchRanges(in: action.title, query: trimmed)
            guard !ranges.isEmpty else { return nil }
            return ActionDrawerActionSearchResult(action: action, titleMatchingRanges: ranges)
        }
        return ActionDrawerSearchResults(actions: matches)
    }

    public func action(for action: WFAction) -> DrawerAction {
        let id = action.identifier ?? ObjectIdentifier(action).debugDescription
        let title = action.localizedName ?? id
        if let existing = snapshotAction(id: id) {
            return existing
        }
        return DrawerAction(id: id, title: title, action: action)
    }

    public func actions(in category: WFContentCategory, query: String? = nil) -> [DrawerActionSection] {
        let filtered = _wfFilterActions(snapshotCategoryActions(category), query: query)
        guard !filtered.isEmpty else { return [] }
        return [DrawerActionSection(id: category.rawValue, localizedTitle: category.rawValue, actions: filtered)]
    }

    public func actions(for appIdentifier: String, query: String? = nil) -> [DrawerActionSection] {
        let filtered = _wfFilterActions(snapshotAppActions()[appIdentifier] ?? [], query: query)
        guard !filtered.isEmpty else { return [] }
        return [DrawerActionSection(id: appIdentifier, localizedTitle: appIdentifier, actions: filtered)]
    }

    public func favorites(query: String? = nil) -> [DrawerActionSection] {
        let favs = _wfFilterActions(snapshotActions().filter { $0.isFavorite }, query: query)
        guard !favs.isEmpty else { return [] }
        return [DrawerActionSection(id: "favorites", localizedTitle: "Favorites", actions: favs)]
    }
}
