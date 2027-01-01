// Copyright (C) 2026 Darling developers
//
// CKSyncEngine, written from Apple's public documentation and the declarations that applications import.
// Darling has no iCloud account or server. The engine keeps the pending changes, tells the delegate when its state
// changed, and fails a manual fetch or send with CKError.notAuthenticated. It never syncs by itself.

@_exported import CloudKit // Clang module
import Foundation

public protocol CKSyncEngineDelegate: AnyObject, Sendable {
    func handleEvent(_ event: CKSyncEngine.Event, syncEngine: CKSyncEngine) async
    func nextRecordZoneChangeBatch(_ context: CKSyncEngine.SendChangesContext, syncEngine: CKSyncEngine) async
        -> CKSyncEngine.RecordZoneChangeBatch?
    func nextFetchChangesOptions(_ context: CKSyncEngine.FetchChangesContext, syncEngine: CKSyncEngine) async
        -> CKSyncEngine.FetchChangesOptions
    func shouldFetchChanges(zoneID: CKRecordZone.ID, syncEngine: CKSyncEngine) async -> Bool
    func relatedApplicationBundleIdentifiers(zoneIDs: [CKRecordZone.ID], recordIDs: [CKRecord.ID],
                                             syncEngine: CKSyncEngine) async -> [String]?
}

extension CKSyncEngineDelegate {
    public func nextFetchChangesOptions(_ context: CKSyncEngine.FetchChangesContext, syncEngine: CKSyncEngine) async
        -> CKSyncEngine.FetchChangesOptions {
        context.options
    }

    public func shouldFetchChanges(zoneID: CKRecordZone.ID, syncEngine: CKSyncEngine) async -> Bool {
        true
    }

    public func relatedApplicationBundleIdentifiers(zoneIDs: [CKRecordZone.ID], recordIDs: [CKRecord.ID],
                                                    syncEngine: CKSyncEngine) async -> [String]? {
        nil
    }
}

public final class CKSyncEngine: @unchecked Sendable {
    public struct Configuration: @unchecked Sendable {
        public var database: CKDatabase
        public var stateSerialization: State.Serialization?
        public var delegate: any CKSyncEngineDelegate
        public var automaticallySync = true
        public var subscriptionID: String?
        public var allowFetchAndModifyConcurrently = false
        public var assetDownloadStagingManager: CKAssetDownloadStagingManager?

        public init(database: CKDatabase, stateSerialization: State.Serialization?, delegate: any CKSyncEngineDelegate) {
            self.database = database
            self.stateSerialization = stateSerialization
            self.delegate = delegate
        }
    }

    public let database: CKDatabase
    public let state: State

    private weak var delegate: (any CKSyncEngineDelegate)?
    private let lock = NSLock()
    private var updateIsWaiting = false
    private var lastDelivery: Task<Void, Never>?

    public init(_ configuration: Configuration) {
        database = configuration.database
        state = State(configuration.stateSerialization)
        delegate = configuration.delegate
        state.didChange = { [weak self] in self?.stateChanged() }
    }

    public func fetchChanges(_ options: FetchChangesOptions = FetchChangesOptions()) async throws {
        throw CKError(.notAuthenticated)
    }

    public func sendChanges(_ options: SendChangesOptions = SendChangesOptions()) async throws {
        throw CKError(.notAuthenticated)
    }

    public func cancelOperations() async {}

    /// One event at a time, in order; changes made before an event is delivered are part of it.
    private func stateChanged() {
        lock.lock()
        defer { lock.unlock() }
        if updateIsWaiting { return }
        updateIsWaiting = true
        lastDelivery = Task { [weak self, lastDelivery] in
            await lastDelivery?.value
            await self?.deliverState()
        }
    }

    private func deliverState() async {
        let update = Event.StateUpdate(stateSerialization: takeWaitingState())
        await delegate?.handleEvent(.stateUpdate(update), syncEngine: self)
    }

    private func takeWaitingState() -> State.Serialization {
        lock.lock()
        updateIsWaiting = false
        lock.unlock()
        return state.serialization
    }
}
