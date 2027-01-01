@preconcurrency import CloudKit
import CoreTransferable
import Darwin
import Foundation
import UniformTypeIdentifiers

private var passed = 0
private var failed = 0

private func check(_ cond: Bool, _ msg: String) {
    if cond {
        passed += 1
        print("PASS \(msg)")
    } else {
        failed += 1
        fputs("FAIL: \(msg)\n", stderr)
    }
}

private enum SampleExportError: Error, Equatable {
    case exporterFailed
    case preparationFailed
}

private final class AtomicCounter: @unchecked Sendable {
    private let lock = NSLock()
    private var _value = 0

    func increment() {
        lock.lock()
        _value += 1
        lock.unlock()
    }

    var value: Int {
        lock.lock()
        defer { lock.unlock() }
        return _value
    }
}

private struct ShareableDoc: Transferable, Sendable {
    enum Mode: Sendable {
        case existing(CKShare)
        case prepared(CKShare, AtomicCounter)
        case failExporter(AtomicCounter)
        case failPrepare(AtomicCounter)
    }

    let mode: Mode
    let container: CKContainer
    let options: CKAllowedSharingOptions

    static var transferRepresentation: some TransferRepresentation {
        CKShareTransferRepresentation { doc in
            switch doc.mode {
            case .existing(let share):
                return .existing(share, container: doc.container, allowedSharingOptions: doc.options)
            case .prepared(let share, let counter):
                return .prepareShare(container: doc.container, allowedSharingOptions: doc.options) {
                    await Task.yield()
                    counter.increment()
                    return share
                }
            case .failExporter(let counter):
                counter.increment()
                throw SampleExportError.exporterFailed
            case .failPrepare(let counter):
                return .prepareShare(container: doc.container) {
                    await Task.yield()
                    counter.increment()
                    throw SampleExportError.preparationFailed
                }
            }
        }
    }
}

@main
struct CloudKitTransferZoneTest {
    static func main() async {
        // 1. Verify all 6 target symbols resolve through CloudKit.framework (which re-exports libswiftCloudKit)
        let handle = dlopen("/System/Library/Frameworks/CloudKit.framework/Versions/A/CloudKit", RTLD_NOW)
        check(handle != nil, "dlopen CloudKit")
        let syms = [
            "$s8CloudKit29CKShareTransferRepresentationV13ExportedShareV07prepareG09container21allowedSharingOptions18preparationHandlerAEyx_GSo11CKContainerC_So09CKAllowedkL0CSo0C0CyYaYbKctFZ",
            "$s8CloudKit29CKShareTransferRepresentationV8exporterACyxGAC13ExportedShareVyx_GxYbKc_tcfC",
            "$s8CloudKit29CKShareTransferRepresentationVMn",
            "$s8CloudKit29CKShareTransferRepresentationVyxG16CoreTransferable0dE0AAMc",
            "$sSo12CKRecordZoneC8CloudKitE6parentAbCE9ReferenceCSgvg",
            "$sSo12CKRecordZoneC8CloudKitE9ReferenceC6zoneIDSo0abG0Cvg",
        ]
        if let handle {
            for sym in syms {
                check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
            }
        }

        // 2. Test CKRecordZone.Reference (zoneID, equality/hash) + CKRecordZone.parent isolation
        let parentID = CKRecordZone(zoneName: "ParentZone").zoneID
        let otherID = CKRecordZone(zoneName: "OtherZone").zoneID
        let childZone = CKRecordZone(zoneName: "ChildZone")
        let siblingZone = CKRecordZone(zoneName: "SiblingZone")
        check(childZone.parent == nil, "CKRecordZone.parent defaults to nil")
        let ref = CKRecordZone.Reference(zoneID: parentID)
        let refSame = CKRecordZone.Reference(zoneID: parentID)
        let refOther = CKRecordZone.Reference(zoneID: otherID)
        check(ref.zoneID.zoneName == "ParentZone", "CKRecordZone.Reference.zoneID returns initialized zoneID")
        check(ref.isEqual(refSame) && ref.hash == refSame.hash && !ref.isEqual(refOther),
              "CKRecordZone.Reference equality and hash follow zoneID")
        childZone.parent = ref
        check(childZone.parent === ref && childZone.parent?.zoneID.zoneName == "ParentZone",
              "CKRecordZone.parent round-trips assigned CKRecordZone.Reference")
        check(siblingZone.parent == nil, "CKRecordZone.parent is isolated per CKRecordZone instance")
        childZone.parent = nil
        check(childZone.parent == nil, "CKRecordZone.parent clears back to nil")

        // 3. Test CKShareTransferRepresentation via CoreTransferable export pipeline
        let container = CKContainer(identifier: "iCloud.org.darlinghq.test")
        let options = CKAllowedSharingOptions(
            allowedParticipantPermissionOptions: .readOnly,
            allowedParticipantAccessOptions: .specifiedRecipientsOnly
        )
        let shareType = UTType(exportedAs: "com.apple.cloudkit.share", conformingTo: .data)

        let existingShare = CKShare(rootRecord: CKRecord(recordType: "Board"))
        existingShare.publicPermission = .readOnly
        let existingDoc = ShareableDoc(mode: .existing(existingShare), container: container, options: options)
        let exportedTypes = existingDoc.exportedContentTypes()
        check(exportedTypes.contains(where: { $0.identifier == "com.apple.cloudkit.share" }),
              "CKShareTransferRepresentation advertises com.apple.cloudkit.share content type")
        do {
            let data = try await existingDoc.exported(as: shareType)
            let decoded = try NSKeyedUnarchiver.unarchivedObject(ofClass: CKShare.self, from: data)
            check(!data.isEmpty && decoded?.recordID == existingShare.recordID && decoded?.publicPermission == .readOnly,
                  "CKShareTransferRepresentation .existing exports decodable CKShare preserving recordID and publicPermission")
        } catch {
            check(false, "CKShareTransferRepresentation .existing threw unexpectedly: \(error)")
        }

        // Verify non-conforming content type is rejected
        var rejectedPlainText = false
        do {
            _ = try await existingDoc.exported(as: .plainText)
        } catch {
            rejectedPlainText = true
        }
        check(rejectedPlainText, "CKShareTransferRepresentation rejects non-conforming UTType.plainText")

        let counter = AtomicCounter()
        let preparedShare = CKShare(rootRecord: CKRecord(recordType: "Canvas"))
        preparedShare.publicPermission = .readWrite
        let preparedDoc = ShareableDoc(mode: .prepared(preparedShare, counter), container: container, options: .standard)
        check(counter.value == 0, "prepareShare preparationHandler not called before export")
        do {
            let data = try await preparedDoc.exported(as: shareType)
            let decoded = try NSKeyedUnarchiver.unarchivedObject(ofClass: CKShare.self, from: data)
            check(counter.value == 1 && !data.isEmpty && decoded?.recordID == preparedShare.recordID && decoded?.publicPermission == .readWrite,
                  "CKShareTransferRepresentation .prepareShare invokes handler once and preserves recordID/publicPermission")
        } catch {
            check(false, "CKShareTransferRepresentation .prepareShare threw unexpectedly: \(error)")
        }

        // 4. Error propagation: CoreTransferable translates exporter/preparation throws to TransferableError.exportFailed
        let failExporterCounter = AtomicCounter()
        let failExporterDoc = ShareableDoc(mode: .failExporter(failExporterCounter), container: container, options: options)
        var caughtExporter = false
        do {
            _ = try await failExporterDoc.exported(as: shareType)
        } catch TransferableError.exportFailed {
            caughtExporter = true
        } catch {
            caughtExporter = false
        }
        check(failExporterCounter.value == 1 && caughtExporter,
              "CKShareTransferRepresentation runs failing exporter and surfaces TransferableError.exportFailed")

        let failPrepCounter = AtomicCounter()
        let failPrepDoc = ShareableDoc(mode: .failPrepare(failPrepCounter), container: container, options: options)
        var caughtPrep = false
        do {
            _ = try await failPrepDoc.exported(as: shareType)
        } catch TransferableError.exportFailed {
            caughtPrep = true
        } catch {
            caughtPrep = false
        }
        check(failPrepCounter.value == 1 && caughtPrep,
              "CKShareTransferRepresentation runs failing preparationHandler and surfaces TransferableError.exportFailed")

        if let h = handle { dlclose(h) }
        print("cloudkit_transfer_zone: \(passed) passed, \(failed) failed")
        if failed == 0 {
            print("PASS all")
        }
        exit(failed == 0 ? 0 : 1)
    }
}
