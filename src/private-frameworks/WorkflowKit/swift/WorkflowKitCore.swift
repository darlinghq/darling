// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@_exported import WorkflowKitObjC
import Foundation

extension String {
    public var ifNotEmpty: String? {
        isEmpty ? nil : self
    }
}

extension WFContentCategory {
    public var symbolName: String {
        switch rawValue.lowercased() {
        case "apps":
            return "square.grid.2x2"
        case "documents":
            return "doc"
        case "favorites":
            return "star"
        case "location":
            return "location"
        case "media":
            return "play.rectangle"
        case "scripting":
            return "gearshape"
        case "sharing":
            return "square.and.arrow.up"
        case "web":
            return "globe"
        default:
            return "square.grid.2x2"
        }
    }
}

extension WFDatabase {
    public func performTransaction<T>(reason: String? = nil, _ body: () throws -> T) throws -> T {
        _ = reason
        let lock = _darlingTransactionLock()
        lock.lock()
        defer { lock.unlock() }
        return try body()
    }

    public func recoverMissingShortcuts() throws -> Int {
        0
    }
}

public struct OrderedDictionary<Key: Hashable, Value> {
    private var orderedKeys: [Key] = []
    private var storage: [Key: Value] = [:]

    public init() {
    }

    public init(uniqueKeysWithValues pairs: [(Key, Value)]) {
        for (k, v) in pairs {
            self[k] = v
        }
    }

    public var keys: [Key] {
        orderedKeys
    }

    public var values: [Value] {
        orderedKeys.compactMap { storage[$0] }
    }

    public var count: Int {
        orderedKeys.count
    }

    public var isEmpty: Bool {
        orderedKeys.isEmpty
    }

    public subscript(key: Key) -> Value? {
        get { storage[key] }
        set {
            if let value = newValue {
                if storage[key] == nil {
                    orderedKeys.append(key)
                }
                storage[key] = value
            } else if storage.removeValue(forKey: key) != nil {
                orderedKeys.removeAll { $0 == key }
            }
        }
    }
}

public enum AggregatedEntry {
    case userShortcut(WFWorkflowReference)
}

public struct AutoShortcutApp: Equatable, Hashable {
    public let localizedName: String

    public init(localizedName: String) {
        self.localizedName = localizedName
    }
}

open class AutoShortcutsAppsDataSource {
    public let organizedCollections: Bool

    public init(organizedCollections: Bool) {
        self.organizedCollections = organizedCollections
    }

    open func getWFWorkflow(for shortcut: WFExecutableAppShortcut) async throws -> WFWorkflow {
        _ = shortcut
        return WFWorkflow()
    }
}

public final class WFShortcutSharingValidator {
    public static func validateForExport(_ workflow: WFWorkflow) throws {
        _ = workflow
    }
}
