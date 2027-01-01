// Copyright (C) 2026 Darling developers
//
// CKSyncEngine: options, scopes, the batches of pending changes, and with the argument "engine" its state and events.
// macOS starts an engine only with an iCloud entitlement, so there run it without the argument. No network is needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -swift-version 5 -target x86_64-apple-macos14.0 -o cloudkit_sync_engine cloudkit_sync_engine.swift
import CloudKit
import Foundation

setvbuf(stdout, nil, _IOLBF, 0)
typealias E = CKSyncEngine
let zone = CKRecordZone.ID(zoneName: "z", ownerName: CKCurrentUserDefaultName), other = CKRecordZone.ID(zoneName: "y", ownerName: CKCurrentUserDefaultName)
func rid(_ s: String, _ z: CKRecordZone.ID = zone) -> CKRecord.ID { CKRecord.ID(recordName: s, zoneID: z) }
var failed = 0
func check(_ n: String, _ ok: Bool) { if !ok { failed += 1 }; print(ok ? "ok:" : "FAIL:", n) }
let f = E.FetchChangesOptions(), s = E.SendChangesOptions()
if case .all = f.scope { check("fetch scope", true) } else { check("fetch scope", false) }
if case .all = s.scope { check("send scope", true) } else { check("send scope", false) }
check("prioritized", f.prioritizedZoneIDs.isEmpty)
check("reason text", E.SyncReason.manual.description == "manual" && E.SyncReason.scheduled.description == "scheduled")
let save = E.PendingRecordZoneChange.saveRecord(rid("a")), del = E.PendingRecordZoneChange.deleteRecord(rid("a")), far = E.PendingRecordZoneChange.saveRecord(rid("a", other))
let scopes: [(String, E.SendChangesOptions.Scope, [Bool])] = [("all", .all, [true, true, true]), ("excluding", .allExcluding([zone]), [false, false, true]), ("zones", .zoneIDs([zone]), [true, true, false]), ("no zones", .zoneIDs([]), [false, false, false]), ("records", .recordIDs([rid("a")]), [true, true, false])]
for (n, c, want) in scopes { check("scope \(n)", [save, del, far].map(c.contains) == want) }
check("equality", save == .saveRecord(rid("a")) && save != del && save != far)
final class Calls: @unchecked Sendable { var n = 0 }
func batch(_ n: String, _ c: [E.PendingRecordZoneChange], _ want: [Int]?, size: @escaping @Sendable (Int) -> Int) async {
    let calls = Calls()
    let b = await E.RecordZoneChangeBatch(pendingChanges: c) { id in
        calls.n += 1; let v = size(Int(id.recordName.dropFirst())!); if v < 0 { return nil }
        let r = CKRecord(recordType: "T", recordID: id); if v > 0 { r["d"] = Data(count: v) as NSData }; return r }
    check("batch \(n)", b.map { [$0.recordsToSave.count, $0.recordIDsToDelete.count, calls.n] } == want)
}
let many = { (n: Int) in (0..<n).map { E.PendingRecordZoneChange.saveRecord(rid("r\($0)")) } }, gone = { (n: Int) in (0..<n).map { E.PendingRecordZoneChange.deleteRecord(rid("d\($0)")) } }
await batch("empty", [], nil) { _ in 0 }
await batch("none given", many(3), nil) { _ in -1 }
await batch("1000", many(1000), [250, 0, 250]) { _ in 0 }
await batch("1000 deletes", gone(1000), [0, 250, 0]) { _ in 0 }
await batch("249 and 5", many(249) + gone(5), [249, 1, 249]) { _ in 0 }
await batch("first 100 missing", many(300), [200, 0, 300]) { $0 < 100 ? -1 : 0 }
for (size, n) in [(10_000, 153), (20_000, 77), (50_000, 31), (100_000, 15), (300_000, 5), (524_000, 3), (530_000, 2), (786_000, 2), (787_000, 1)] { await batch("each \(size)", many(200), [n, 0, n + 1]) { _ in size } }
await batch("small huge small", many(3), [1, 0, 2]) { [10, 3_000_000, 10][$0] }
await batch("huge alone", many(1), [1, 0, 1]) { _ in 3_000_000 }
await batch("ends before deletes", many(2) + gone(3), [1, 0, 2]) { _ in 900_000 }

final class Delegate: CKSyncEngineDelegate, @unchecked Sendable {
    private let lock = NSLock()
    private var states: [E.State.Serialization] = [], others = 0, running = 0, overlapped = false, adds = false
    func locked<T>(_ body: () -> T) -> T { lock.lock(); defer { lock.unlock() }; return body() }
    func addInNextEvent() { locked { adds = true } }
    var last: E.State.Serialization? { locked { states.last } }
    var isSound: Bool { locked { states.count >= 2 && others == 0 && !overlapped } }

    func handleEvent(_ event: E.Event, syncEngine: E) async {
        let add: Bool = locked {
            running += 1; if running > 1 { overlapped = true }
            if case .stateUpdate(let update) = event { states.append(update.stateSerialization) } else { others += 1 }
            defer { adds = false }
            return adds
        }
        if add { syncEngine.state.add(pendingRecordZoneChanges: [.saveRecord(rid("added in the event"))]) }
        try? await Task.sleep(nanoseconds: 50_000_000)
        locked { running -= 1 }
    }
    func nextRecordZoneChangeBatch(_ context: E.SendChangesContext, syncEngine: E) async -> E.RecordZoneChangeBatch? { nil }
}

func zones(_ state: E.State) -> [String] {
    state.pendingDatabaseChanges.map { change in
        switch change {
        case .saveZone(let zone): return "save " + zone.zoneID.zoneName
        case .deleteZone(let zoneID): return "delete " + zoneID.zoneName
        @unknown default: return "other"
        }
    }
}

func code(_ body: () async throws -> Void) async -> CKError.Code? {
    do { try await body(); return nil } catch { return (error as? CKError)?.code }
}

if CommandLine.arguments.contains("engine") {
    let database = CKContainer(identifier: "iCloud.org.darlinghq.sync").privateCloudDatabase, delegate = Delegate()
    let engine = E(E.Configuration(database: database, stateSerialization: nil, delegate: delegate)), state = engine.state
    check("database", engine.database === database)
    check("empty at first", state.pendingRecordZoneChanges.isEmpty && state.pendingDatabaseChanges.isEmpty && !state.hasPendingUntrackedChanges)
    let b = E.PendingRecordZoneChange.saveRecord(rid("b"))
    state.add(pendingRecordZoneChanges: [save, b, save]); check("no duplicates", state.pendingRecordZoneChanges == [b, save])
    state.add(pendingRecordZoneChanges: [del]); check("delete replaces save", state.pendingRecordZoneChanges == [b, del])
    state.remove(pendingRecordZoneChanges: [save]); check("remove needs the same change", state.pendingRecordZoneChanges == [b, del])
    state.add(pendingDatabaseChanges: [.saveZone(CKRecordZone(zoneID: other)), .deleteZone(zone)]); check("zones", zones(state) == ["save y", "delete z"])
    state.hasPendingUntrackedChanges = true; check("untracked", state.hasPendingUntrackedChanges)
    check("fetch without an account", await code { try await engine.fetchChanges() } == .notAuthenticated)
    check("send without an account", await code { try await engine.sendChanges() } == .notAuthenticated)
    await engine.cancelOperations()
    try await Task.sleep(nanoseconds: 500_000_000)
    delegate.addInNextEvent(); state.hasPendingUntrackedChanges = false
    try await Task.sleep(nanoseconds: 1_000_000_000)
    check("state events", delegate.isSound)
    check("a state was reported", delegate.last != nil)
    if let last = delegate.last {
        let saved = try JSONDecoder().decode(E.State.Serialization.self, from: JSONEncoder().encode(last))
        let again = E(E.Configuration(database: database, stateSerialization: saved, delegate: delegate)).state
        check("restored records", again.pendingRecordZoneChanges == [b, del, .saveRecord(rid("added in the event"))])
        check("restored zones", zones(again) == ["save y", "delete z"])
        again.remove(pendingDatabaseChanges: [.saveZone(CKRecordZone(zoneID: other))]); check("restored zone can be removed", zones(again) == ["delete z"])
        let start = Date(); again.add(pendingRecordZoneChanges: many(10_000)); again.remove(pendingRecordZoneChanges: many(10_000))
        check("many changes", again.pendingRecordZoneChanges.count == 3 && Date().timeIntervalSince(start) < 20)
    }
}
print(failed == 0 ? "PASS: cloudkit_sync_engine" : "FAIL: cloudkit_sync_engine, \(failed) checks")
exit(failed == 0 ? 0 : 1)
