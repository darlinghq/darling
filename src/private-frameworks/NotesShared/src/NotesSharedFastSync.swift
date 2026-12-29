// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import GroupActivities

public enum FastSync {
    public enum Notes {}
    public enum PaperKit {}

    public struct MessageVersion: Comparable, CustomStringConvertible, Codable {
        private let number: Int

        public static var current: MessageVersion { MessageVersion(number: 1) }
        public var description: String { "\(number)" }

        public static func < (lhs: MessageVersion, rhs: MessageVersion) -> Bool {
            lhs.number < rhs.number
        }
    }

    public struct PaperKitMessage: FastSyncMessage {
        public let data: Data

        public init(data: Data) {
            self.data = data
        }
    }

    public struct SelectionMessage: FastSyncMessage, CustomStringConvertible {
        public let replicaID: UUID
        public let selectionStateData: Data

        public init(replicaID: UUID, selectionStateData: Data) {
            self.replicaID = replicaID
            self.selectionStateData = selectionStateData
        }

        public var description: String { "SelectionMessage(\(replicaID), \(selectionStateData.count) bytes)" }
    }

    public struct NoteContentMessage: FastSyncMessage {
        public let recordBatchData: Data

        public init(recordBatchData: Data) {
            self.recordBatchData = recordBatchData
        }
    }

    // What the collection holds is not known: it is empty.
    public struct MessageContainer<Domain>: Codable, Collection {
        public let version: MessageVersion

        public init<Message: FastSyncMessage>(message: Message) {
            unimplemented("FastSync.MessageContainer.init(message:)")
            version = .current
        }

        public var startIndex: Int { 0 }
        public var endIndex: Int { 0 }
        public func index(after index: Int) -> Int { index + 1 }
        public subscript(position: Int) -> Data { preconditionFailure("MessageContainer is empty") }
    }
}

public protocol FastSyncMessage: Codable {}

public enum FastSyncError: Error {
    case fastSyncDisabled
    case noPermission(String, String)
    case unsupportedNote(detail: String)
    case handleNotInShare(detail: String)
    case notAcceptedShare(detail: String)
    case messageSendFailed(detail: String)
    case sessionUnknownState(detail: String)
    case failedToCreateSession(detail: String)
    case joinSessionMoreThanOnce
    case leaveSessionMoreThanOnce
}

public enum MessageChunking {
    // No case is known, so no message can be made or decoded.
    public enum Message<Payload>: Codable {
        public init(from decoder: Decoder) throws {
            throw UnimplementedError("MessageChunking.Message.init(from:)")
        }

        public func encode(to encoder: Encoder) throws {}
    }

    public struct UnsafeAppendingAccumulator {
        public init() {}

        public mutating func process<Payload: Codable & Sendable>(incoming message: Message<Payload>) throws -> Payload? {
            unimplemented("MessageChunking.UnsafeAppendingAccumulator.process(incoming:)")
            return nil
        }
    }
}

extension GroupSessionMessenger {
    public func ic_sendChunked<Payload: Codable & Sendable>(_ payload: Payload, size: Int) async throws {
        throw UnimplementedError("GroupSessionMessenger.ic_sendChunked(_:size:)")
    }
}
