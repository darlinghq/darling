// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public struct ActivityEventObject: Codable {}

public struct ActivityEventParticipant: Codable {
    public init?(cloudSyncingObject: ICCloudSyncingObject) {
        unimplemented("ActivityEventParticipant.init(cloudSyncingObject:)")
        return nil
    }
}

public struct PersistedActivityEvent {
    public enum Activities: Codable {
        case addParticipant(participant: ActivityEventParticipant)
        case removeParticipant(participant: ActivityEventParticipant)
    }

    public let timestamp: Date
    public let object: ActivityEventObject
    public let participant: ActivityEventParticipant
    public let activity: Activities

    public init(timestamp: Date, object: ActivityEventObject, participant: ActivityEventParticipant,
                activity: Activities) {
        self.timestamp = timestamp
        self.object = object
        self.participant = participant
        self.activity = activity
    }
}

public struct FallbackActivityEvent {
    public let timestamp: Date
    public let object: ActivityEventObject
    public let participant: ActivityEventParticipant
    public let minimumSupportedNotesVersion: ICNotesVersion
    public let typeName: String
    public let localizedFallbackTitle: String

    public init(timestamp: Date, object: ActivityEventObject, participant: ActivityEventParticipant,
                minimumSupportedNotesVersion: ICNotesVersion, typeName: String, localizedFallbackTitle: String) {
        self.timestamp = timestamp
        self.object = object
        self.participant = participant
        self.minimumSupportedNotesVersion = minimumSupportedNotesVersion
        self.typeName = typeName
        self.localizedFallbackTitle = localizedFallbackTitle
    }
}

extension ICNotesVersion: Codable {}

extension ICCloudSyncingObject {
    public static func cloudSyncingObjectActivityEvent(for event: PersistedActivityEvent,
                                                       fallback: FallbackActivityEvent?) -> ICCloudSyncingObjectActivityEvent? {
        unimplemented("ICCloudSyncingObject.cloudSyncingObjectActivityEvent(for:fallback:)")
        return nil
    }

    public static func cloudSyncingObjectActivityEvent(forData data: Data,
                                                       fallback: FallbackActivityEvent?) -> ICCloudSyncingObjectActivityEvent {
        unimplemented("ICCloudSyncingObject.cloudSyncingObjectActivityEvent(forData:fallback:)")
        return ICCloudSyncingObjectActivityEvent()
    }

    public static func fallbackActivityEvent(for event: ICCloudSyncingObjectActivityEvent) -> FallbackActivityEvent? {
        unimplemented("ICCloudSyncingObject.fallbackActivityEvent(for:)")
        return nil
    }

    public static func persistedActivityEvent(for event: ICCloudSyncingObjectActivityEvent) -> PersistedActivityEvent? {
        unimplemented("ICCloudSyncingObject.persistedActivityEvent(for:)")
        return nil
    }

    public var cloudSyncingObjectActivityEvents: [ICCloudSyncingObjectActivityEvent] {
        get {
            unimplemented("ICCloudSyncingObject.cloudSyncingObjectActivityEvents")
            return []
        }
        set {
            unimplemented("ICCloudSyncingObject.cloudSyncingObjectActivityEvents setter")
        }
    }

    public func persist(activity: PersistedActivityEvent.Activities, for object: ICCloudSyncingObject?,
                        timestamp: Date) -> ICCloudSyncingObjectActivityEvent? {
        unimplemented("ICCloudSyncingObject.persist(activity:for:timestamp:)")
        return nil
    }
}

extension ICActivityStreamDigest {
    public struct Summary {
        public struct Participants {
            public var userIds: [String] { [] }
        }

        public var isNavigable: Bool { false }
        public var participants: Participants { Participants() }
    }
}
