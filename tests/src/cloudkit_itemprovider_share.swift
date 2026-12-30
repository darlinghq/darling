import CloudKit
import Darwin
import Foundation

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

private enum SampleShareError: Error, Equatable {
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

private func loadRegisteredShare(from provider: NSItemProvider) async -> (CKShare?, Error?) {
    await withCheckedContinuation { cont in
        provider.loadItem(forTypeIdentifier: "com.apple.cloudkit.share", options: nil) { item, error in
            cont.resume(returning: (item as? CKShare, error))
        }
    }
}

@main
struct CloudKitItemProviderShareTest {
    static func main() async {
        // 1. Verify both symbols resolve through CloudKit.framework (which re-exports libswiftCloudKit)
        let handle = dlopen("/System/Library/Frameworks/CloudKit.framework/Versions/A/CloudKit", RTLD_NOW)
        check(handle != nil, "dlopen CloudKit")
        let syms = [
            "$sSo14NSItemProviderC8CloudKitE15registerCKShare_9container21allowedSharingOptionsySo0F0C_So11CKContainerCSo09CKAllowediJ0CtF",
            "$sSo14NSItemProviderC8CloudKitE15registerCKShare9container21allowedSharingOptions18preparationHandlerySo11CKContainerC_So09CKAllowediJ0CSo0F0CyYaYbKctF",
        ]
        for sym in syms {
            check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
        }

        let container = CKContainer(identifier: "iCloud.org.darlinghq.test")
        let options = CKAllowedSharingOptions(
            allowedParticipantPermissionOptions: .readOnly,
            allowedParticipantAccessOptions: .specifiedRecipientsOnly
        )

        // 2. Sync registerCKShare(_:container:allowedSharingOptions:) with explicit options & default argument
        let rootRecord = CKRecord(recordType: "Note")
        let syncShare = CKShare(rootRecord: rootRecord)
        let syncProvider = NSItemProvider()
        syncProvider.registerCKShare(syncShare, container: container, allowedSharingOptions: options)
        check(syncProvider.hasItemConforming(toTypeIdentifier: "com.apple.cloudkit.share"),
              "sync registerCKShare registers com.apple.cloudkit.share")
        let (loadedSync, syncErr) = await loadRegisteredShare(from: syncProvider)
        check(syncErr == nil && loadedSync === syncShare,
              "sync registerCKShare loads exact registered CKShare without error")

        let syncDefaultProvider = NSItemProvider()
        syncDefaultProvider.registerCKShare(syncShare, container: container)
        check(syncDefaultProvider.hasItemConforming(toTypeIdentifier: "com.apple.cloudkit.share"),
              "sync registerCKShare default options registers com.apple.cloudkit.share")
        let (loadedSyncDefault, syncDefaultErr) = await loadRegisteredShare(from: syncDefaultProvider)
        check(syncDefaultErr == nil && loadedSyncDefault === syncShare,
              "sync registerCKShare default options loads exact registered CKShare")

        // 3. Async registerCKShare(container:allowedSharingOptions:preparationHandler:) default options,
        //    laziness, actual async suspension, and success path
        let asyncProvider = NSItemProvider()
        let preparedShare = CKShare(rootRecord: CKRecord(recordType: "Folder"))
        let invocations = AtomicCounter()
        asyncProvider.registerCKShare(container: container) {
            await Task.yield()
            invocations.increment()
            return preparedShare
        }
        check(asyncProvider.hasItemConforming(toTypeIdentifier: "com.apple.cloudkit.share"),
              "async registerCKShare registers com.apple.cloudkit.share")
        check(invocations.value == 0,
              "async registerCKShare preparationHandler is lazy (not called before loadItem)")
        let (loadedAsync, asyncErr) = await loadRegisteredShare(from: asyncProvider)
        check(invocations.value == 1,
              "async registerCKShare invokes preparationHandler exactly once on loadItem")
        check(asyncErr == nil && loadedAsync === preparedShare,
              "async registerCKShare returns prepared CKShare after async suspension")

        // 4. Async registerCKShare error propagation path
        let failProvider = NSItemProvider()
        failProvider.registerCKShare(container: container, allowedSharingOptions: options) {
            await Task.yield()
            throw SampleShareError.preparationFailed
        }
        check(failProvider.hasItemConforming(toTypeIdentifier: "com.apple.cloudkit.share"),
              "async failing registerCKShare registers com.apple.cloudkit.share")
        let (loadedFail, failErr) = await loadRegisteredShare(from: failProvider)
        check(loadedFail == nil && (failErr as? SampleShareError) == .preparationFailed,
              "async registerCKShare propagates exact SampleShareError.preparationFailed")

        print("cloudkit_itemprovider_share: \(passed) passed, \(failed) failed")
        if failed == 0 {
            print("PASS all")
        }
        exit(failed == 0 ? 0 : 1)
    }
}
