// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// What intents can name. Darling keeps no reminders, so queries find nothing and pictures are absent.
// GUESS (all behaviour here): the framework is private and undocumented; only the signatures are known.

import AppIntents
import Foundation
import RemindersAppIntentsShim

extension REMObjectID: @retroactive @unchecked Sendable {}

public struct AppEntityID: Hashable, Sendable, EntityIdentifierConvertible {
    let objectID: REMObjectID

    public init(objectID: REMObjectID) {
        self.objectID = objectID
    }

    // GUESS: Darling's REMObjectID has no identifier of its own, so this is its description, which holds the address.
    // It stays the same only while the object lives, and equality is the object's identity.
    public var entityIdentifierString: String { objectID.description }

    // There is no store to find the object in again.
    public static func entityIdentifier(for entityIdentifierString: String) -> AppEntityID? { nil }
}

public enum SectionEntityID: Hashable, Sendable, EntityIdentifierConvertible {
    case sectioned(AppEntityID)
    case sectionless(AppEntityID)

    public var entityIdentifierString: String {
        switch self {
        case .sectioned(let id): return "sectioned:" + id.entityIdentifierString
        case .sectionless(let id): return "sectionless:" + id.entityIdentifierString
        }
    }

    public static func entityIdentifier(for entityIdentifierString: String) -> SectionEntityID? { nil }
}

public struct NoReminderEntitiesQuery<Entity: AppEntity>: EntityQuery {
    public init() {}

    public func entities(for identifiers: [Entity.ID]) async throws -> [Entity] { [] }
}

public struct ListEntity: AppEntity {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "List" }
    public static var defaultQuery: NoReminderEntitiesQuery<ListEntity> { .init() }

    public let id: AppEntityID
    let name: String

    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(name)") }
}

public struct GroupEntity: AppEntity {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Group" }
    public static var defaultQuery: NoReminderEntitiesQuery<GroupEntity> { .init() }

    public let id: AppEntityID
    let name: String

    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(name)") }
}

public struct ReminderEntity: AppEntity {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Reminder" }
    public static var defaultQuery: NoReminderEntitiesQuery<ReminderEntity> { .init() }

    public let id: AppEntityID
    let name: String

    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(name)") }
}

// GUESS: both are for classes only, which the names do not say.
public protocol ListEntityDeferredPropertyPerforming: AnyObject {}
public protocol SectionEntityDeferredPropertyPerforming: AnyObject {}

public struct SectionEntity: AppEntity {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Section" }
    public static var defaultQuery: NoReminderEntitiesQuery<SectionEntity> { .init() }

    public let id: SectionEntityID
    let name: String
    public let list: ListEntity
    let isCollapsed: Bool

    // No property is fetched later, so the performer is not kept.
    // GUESS: the performer is passed as a class reference. Unlike ttrAdd, this cannot leave it unread: an initializer
    // owns its arguments and releases this one, and borrowing it would change the symbol's name. If the protocol is
    // not for classes only, a caller crashes here.
    public init(id: SectionEntityID, name: String, list: ListEntity, isCollapsed: Bool,
                deferredPropertyPerformer: (any SectionEntityDeferredPropertyPerforming)?) {
        self.id = id
        self.name = name
        self.list = list
        self.isCollapsed = isCollapsed
    }

    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(name)") }

    public static func sectioned(
        from section: REMListSection,
        deferredPropertyPerformer: (any ListEntityDeferredPropertyPerforming
            & SectionEntityDeferredPropertyPerforming)?) -> SectionEntity {
        empty()
    }

    public static func sectioned(
        from section: REMSmartListSection, parentList: REMList?,
        deferredPropertyPerformer: (any ListEntityDeferredPropertyPerforming
            & SectionEntityDeferredPropertyPerforming)?) -> SectionEntity {
        empty()
    }

    // The result cannot be absent, and a section of Darling's ReminderKit has no data to copy.
    private static func empty() -> SectionEntity {
        let list = ListEntity(id: AppEntityID(objectID: REMObjectID()), name: "")
        return SectionEntity(id: .sectioned(AppEntityID(objectID: REMObjectID())), name: "", list: list,
                             isCollapsed: false, deferredPropertyPerformer: nil)
    }
}

public struct UpdatedSectionInfo {
    let originalEntity: SectionEntity
    let updatedEntity: SectionEntity

    public init(originalEntity: SectionEntity, updatedEntity: SectionEntity) {
        self.originalEntity = originalEntity
        self.updatedEntity = updatedEntity
    }
}

public enum SmartListType: Hashable, Sendable {
    case all, today, flagged, assigned, completed, scheduled

    public init?(remSmartListType: REMSmartListType) {
        let types: [SmartListType] = [.all, .today, .flagged, .assigned, .completed, .scheduled]
        guard let type = types.first(where: { $0.remSmartListType == remSmartListType }) else { return nil }
        self = type
    }

    public var remSmartListType: REMSmartListType {
        switch self {
        case .all: return REMSmartListType(rawValue: REMSmartListTypeAll)
        case .today: return REMSmartListType(rawValue: REMSmartListTypeToday)
        case .flagged: return REMSmartListType(rawValue: REMSmartListTypeFlagged)
        case .assigned: return REMSmartListType(rawValue: REMSmartListTypeAssigned)
        case .completed: return REMSmartListType(rawValue: REMSmartListTypeCompleted)
        case .scheduled: return REMSmartListType(rawValue: REMSmartListTypeScheduled)
        }
    }

    public var id: String { remSmartListType.rawValue }

    public var title: String {
        switch self {
        case .all: return "All"
        case .today: return "Today"
        case .flagged: return "Flagged"
        case .assigned: return "Assigned"
        case .completed: return "Completed"
        case .scheduled: return "Scheduled"
        }
    }
}

public struct ColorEntity: Sendable {}
public struct ListBadgeEntity: Sendable {}

open class AnyListEntityLazyImage {
    public enum Parameters {
        case smartList(SmartListType)
        case list(Bool, ListBadgeEntity?, ColorEntity?, Bool?)
    }

    public init(for parameters: Parameters) {}

    public final var displayRepresentationImage: DisplayRepresentation.Image? { nil }
}
