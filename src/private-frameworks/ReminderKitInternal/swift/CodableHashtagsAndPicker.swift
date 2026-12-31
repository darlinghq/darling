// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import ReminderKit

public final class REMObjectID_Codable: Codable, Equatable, Hashable {
    public let entityName: String
    public let uuid: UUID

    public init(entityName: String = "REMObject", uuid: UUID = UUID()) {
        self.entityName = entityName
        self.uuid = uuid
    }

    public init(objectID: REMObjectID) {
        self.entityName = "REMObjectID"
        let ptr = UInt64(bitPattern: Int64(Int(bitPattern: Unmanaged.passUnretained(objectID).toOpaque())))
        let bytes: uuid_t = (
            0x52, 0x45, 0x4D, 0x4F, 0x49, 0x44, 0x00, 0x00,
            UInt8((ptr >> 56) & 0xFF), UInt8((ptr >> 48) & 0xFF),
            UInt8((ptr >> 40) & 0xFF), UInt8((ptr >> 32) & 0xFF),
            UInt8((ptr >> 24) & 0xFF), UInt8((ptr >> 16) & 0xFF),
            UInt8((ptr >> 8) & 0xFF), UInt8(ptr & 0xFF)
        )
        self.uuid = UUID(uuid: bytes)
    }

    public static func == (lhs: REMObjectID_Codable, rhs: REMObjectID_Codable) -> Bool {
        lhs.entityName == rhs.entityName && lhs.uuid == rhs.uuid
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(entityName)
        hasher.combine(uuid)
    }
}

public final class REMList_Codable: Codable {
    public let objectID: REMObjectID_Codable
    public let name: String

    public init(objectID: REMObjectID_Codable = REMObjectID_Codable(), name: String = "") {
        self.objectID = objectID
        self.name = name
    }
}

public final class REMSmartList_Codable: Codable {
    public let objectID: REMObjectID_Codable
    public let smartListType: String

    public init(objectID: REMObjectID_Codable = REMObjectID_Codable(), smartListType: String = "") {
        self.objectID = objectID
        self.smartListType = smartListType
    }
}

public final class REMReminder_Codable: Codable {
    public let objectID: REMObjectID_Codable
    public let title: String

    public init(objectID: REMObjectID_Codable = REMObjectID_Codable(), title: String = "") {
        self.objectID = objectID
        self.title = title
    }

    public init(reminder: REMReminder) {
        self.objectID = REMObjectID_Codable(entityName: "REMReminder")
        self.title = ""
        _ = reminder
    }
}

extension REMObjectID {
    public var codable: REMObjectID_Codable {
        REMObjectID_Codable(objectID: self)
    }
}

extension REMReminder {
    public var codable: REMReminder_Codable {
        REMReminder_Codable(reminder: self)
    }
}

public enum REMHashtagLabelSpecifier: Equatable, Hashable, CustomStringConvertible {
    public enum Operation: Equatable, Hashable {
        case and
        case or
    }

    case labels(Set<String>, Set<String>, Operation)
    case noLabels
    case allLabels

    public static var empty: REMHashtagLabelSpecifier {
        .labels([], [], .and)
    }

    public static func labels(_ labels: Set<String>) -> REMHashtagLabelSpecifier {
        .labels(labels, [], .and)
    }

    public var isEmpty: Bool {
        switch self {
        case .labels(let included, let excluded, _):
            return included.isEmpty && excluded.isEmpty
        case .noLabels, .allLabels:
            return false
        }
    }

    public var description: String {
        switch self {
        case .noLabels:
            return "noLabels"
        case .allLabels:
            return "allLabels"
        case .labels(let included, let excluded, let op):
            let opStr = op == .and ? "AND" : "OR"
            let inc = included.sorted().joined(separator: ",")
            let exc = excluded.sorted().joined(separator: ",")
            return "labels(include:[\(inc)], exclude:[\(exc)], op:\(opStr))"
        }
    }

    public static func == (lhs: REMHashtagLabelSpecifier, rhs: REMHashtagLabelSpecifier) -> Bool {
        switch (lhs, rhs) {
        case (.noLabels, .noLabels), (.allLabels, .allLabels):
            return true
        case (.labels(let li, let le, let lo), .labels(let ri, let re, let ro)):
            return li == ri && le == re && lo == ro
        default:
            return false
        }
    }
}

public struct REMHashtagLabelCollection: Equatable, Hashable {
    public let labels: [String]

    public var isEmpty: Bool {
        labels.isEmpty
    }

    public init(labels: [String]) {
        self.labels = Self.sortedLabels(from: labels)
    }

    public init<S: Sequence>(hashtags: S) where S.Element == REMHashtag {
        var names: [String] = []
        for tag in hashtags {
            let name = String(describing: tag)
            if !name.isEmpty {
                names.append(name)
            }
        }
        self.labels = Self.sortedLabels(from: names)
    }

    public static func sortedLabels<S: Sequence>(from labels: S) -> [String] where S.Element == String {
        var seen: Set<String> = []
        var unique: [String] = []
        for label in labels where !label.isEmpty && seen.insert(label).inserted {
            unique.append(label)
        }
        return unique.sorted {
            let cmp = $0.localizedCaseInsensitiveCompare($1)
            return cmp != .orderedSame ? cmp == .orderedAscending : $0 < $1
        }
    }

    public func union(_ other: REMHashtagLabelCollection) -> REMHashtagLabelCollection {
        REMHashtagLabelCollection(labels: labels + other.labels)
    }

    public func subtracting(_ other: REMHashtagLabelCollection) -> REMHashtagLabelCollection {
        let excluded = Set(other.labels)
        return REMHashtagLabelCollection(labels: labels.filter { !excluded.contains($0) })
    }

    public func isDisjoint(with other: REMHashtagLabelCollection) -> Bool {
        Set(labels).isDisjoint(with: other.labels)
    }

    public func isSuperset(of other: REMHashtagLabelCollection) -> Bool {
        Set(labels).isSuperset(of: other.labels)
    }
}

public final class REMHashtagLabelDataView {
    public enum HashtagLabelInFilterFetchStyle: Equatable, Hashable {
        case store
    }

    public final class AllHashtagLabelsInvocation {
        public enum SortingStyle: Equatable, Hashable {
            case alphabetical
        }
    }

    public static func fetchAllHashtagLabels(
        store: REMStore,
        sortingStyle: AllHashtagLabelsInvocation.SortingStyle,
        includeDetails: Bool
    ) throws -> [REMHashtagLabel] {
        _ = store
        _ = sortingStyle
        _ = includeDetails
        return []
    }

    public static func fetchSmartListHashtagLabels(
        store: REMStore,
        fetchStyle: HashtagLabelInFilterFetchStyle
    ) throws -> ([String], isUpToDate: Bool) {
        _ = store
        _ = fetchStyle
        return ([], isUpToDate: true)
    }
}

public final class REMSuggestedAttributesElector {
    public struct ExcludedAttributes: OptionSet {
        public let rawValue: Int

        public init(rawValue: Int) {
            self.rawValue = rawValue
        }

        public static let lists = ExcludedAttributes(rawValue: 1 << 0)
        public static let dueDates = ExcludedAttributes(rawValue: 1 << 1)
        public static let nonAssignableLists = ExcludedAttributes(rawValue: 1 << 2)
        public static let listsFromOtherAccounts = ExcludedAttributes(rawValue: 1 << 3)
    }
}

public final class REMListPickerDataView {
    public enum PickerMode {
        case allAccounts
        case cloudKitOnlyAccounts
        case specificAccount(REMObjectID_Codable)
    }
}
