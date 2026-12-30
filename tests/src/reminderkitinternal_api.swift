// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Accounts
import Combine
import Contacts
import CoreLocation
import Darwin
import Dispatch
import Foundation
import ReminderKit
import ReminderKitInternal
import UserNotifications

private final class WeakHolder {
    var received: [String] = []
}

private final class TestRegion: CLCircularRegion {
    let testCenter: CLLocationCoordinate2D
    let testRadius: Double

    static let installed: Bool = {
        let centerBlock: @convention(block) (AnyObject) -> CLLocationCoordinate2D = { obj in
            (obj as! TestRegion).testCenter
        }
        let radiusBlock: @convention(block) (AnyObject) -> Double = { obj in
            (obj as! TestRegion).testRadius
        }
        _ = class_addMethod(
            TestRegion.self,
            NSSelectorFromString("center"),
            imp_implementationWithBlock(centerBlock),
            "{CLLocationCoordinate2D=dd}@:"
        )
        _ = class_addMethod(
            TestRegion.self,
            NSSelectorFromString("radius"),
            imp_implementationWithBlock(radiusBlock),
            "d@:"
        )
        return true
    }()

    init(lat: Double, lon: Double, radius: Double) {
        _ = Self.installed
        self.testCenter = CLLocationCoordinate2D(latitude: lat, longitude: lon)
        self.testRadius = radius
        super.init()
    }
}

private struct TestOpParams: REMAsyncOperationParams {
    let cacheKey: String
}

@main
enum ReminderKitInternalAPITest {
    static func main() {
        var passed = 0
        var failed = 0

        func check(_ cond: Bool, _ msg: String) {
            if cond {
                passed += 1
            } else {
                failed += 1
                print("FAIL: \(msg)")
            }
        }

        // 1. Verify C symbol _rdi_os_crash is exported (before spawning threads)
        let crashSym = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "rdi_os_crash")
        check(crashSym != nil, "dlsym(rdi_os_crash) non-nil")

        // 2. Utilities, OrderedSet, throwingCast, queues
        ReminderKitInternalVerify()
        REM_os_activity.labelUserAction("test_action")
        check(zalgo !== zalgoIfMain, "zalgo and zalgoIfMain distinct")
        check(RDIDispatchQueue.backgroundQueue !== RDIDispatchQueue.storeQueue, "dispatch queues distinct")
        check(RDIDispatchQueue.utilityQueue !== RDIDispatchQueue.storeUserInteractiveQueue, "utility vs ui queue")
        check((try? throwingCast(42 as Any, as: Int.self)) == 42, "throwingCast success")
        do {
            _ = try throwingCast("hello" as Any, as: Int.self, failureMessage: "bad int")
            check(false, "throwingCast should fail")
        } catch {
            check(error.localizedDescription.contains("bad int"), "throwingCast failureMessage")
        }
        check(Array(OrderedSet(["b", "a", "b", "c", "a"])) == ["b", "a", "c"], "OrderedSet order+dedup")

        // 3. Synchronous & asynchronous Promise, Promise(task:), Promise.all (Optional + rejection), DeferredPromise
        var chainResult: String?
        var alwaysRan = false
        _ = firstly {
            Promise<Int>(value: 21)
        }.then(on: zalgo) { value in
            Promise<Int>(value: value * 2)
        }.then(on: zalgo) { value in
            "ans=\(value)"
        }.always(on: zalgo) {
            alwaysRan = true
        }.then(on: zalgo) { chainResult = $0 }
        check(chainResult == "ans=42" && alwaysRan, "Promise sync chain + always")

        let asyncPromiseSem = DispatchSemaphore(value: 0)
        var asyncPromiseOut = 0
        _ = Promise<Int> { fulfill, _ in
            DispatchQueue.global().async { fulfill(123) }
        }.then(on: zalgo) { value in
            asyncPromiseOut = value * 2
            asyncPromiseSem.signal()
        }
        check(asyncPromiseSem.wait(timeout: .now() + 5) == .success && asyncPromiseOut == 246, "async Promise(resolver:) retains until settled")

        let taskPromiseSem = DispatchSemaphore(value: 0)
        var taskPromiseOut = ""
        _ = Promise<String>(task: Task { "from-task" }).then(on: zalgo) { val in
            taskPromiseOut = val
            taskPromiseSem.signal()
        }
        check(taskPromiseSem.wait(timeout: .now() + 5) == .success && taskPromiseOut == "from-task", "Promise(task:) resolves")

        var caughtError: Error?
        var nilResult: Int? = 99
        _ = Promise<Int>(error: PromiseError.cancelled)
            .error(on: zalgo) { caughtError = $0 }
            .errorAsNil()
            .then(on: zalgo) { nilResult = $0 }
        check((caughtError as? PromiseError) == .cancelled && nilResult == nil, "Promise error + errorAsNil")

        var castOut: String?
        _ = Promise<Any>(value: "ok").cast(as: String.self).then(on: zalgo) { castOut = $0 }
        check(castOut == "ok", "Promise.cast")

        let dp = DeferredPromise<Int>()
        var dpVal = 0
        _ = dp.promise?.then(on: zalgo) { dpVal = $0 }
        dp.resolve(77)
        dp.resolve(88)
        check(dpVal == 77, "DeferredPromise resolves once")

        var abandonedErr: Error?
        do {
            let temp = DeferredPromise<Int>()
            _ = temp.promise?.error(on: zalgo) { abandonedErr = $0 }
        }
        check((abandonedErr as? PromiseError) == .abandoned, "DeferredPromise deinit abandons")

        var allOptVals: [Int?]?
        _ = Promise.all(on: zalgo, [Promise<Int?>(value: 1), Promise<Int?>(value: nil), Promise<Int?>(value: 3)])
            .then(on: zalgo) { allOptVals = $0 }
        check(allOptVals == [1, nil, 3], "Promise.all preserves Optional nil elements")

        var allErr: Error?
        _ = Promise.all(on: zalgo, [Promise<Int>(value: 1), Promise<Int>(error: PromiseError.cancelled)])
            .error(on: zalgo) { allErr = $0 }
        check((allErr as? PromiseError) == .cancelled, "Promise.all propagates rejection")

        // 4. Combine: InitiallyEmptyCurrentValueSubject (incl. post-completion), sink(weakTarget:), sinkNextOutput, firstValue, rem_bufferedValues
        let subject = InitiallyEmptyCurrentValueSubject<Int, Never>()
        var earlyValues: [Int] = []
        let c1 = subject.sink { earlyValues.append($0) }
        check(earlyValues.isEmpty, "InitiallyEmptyCurrentValueSubject starts empty")
        subject.send(10)
        subject.send(20)
        var lateValues: [Int] = []
        let c2 = subject.sink { lateValues.append($0) }
        subject.send(30)
        subject.send(completion: .finished)
        var postCompleteValues: [Int] = []
        var postCompleted = false
        let c3 = subject.sink(
            receiveCompletion: { _ in postCompleted = true },
            receiveValue: { postCompleteValues.append($0) }
        )
        c1.cancel(); c2.cancel(); c3.cancel()
        check(earlyValues == [10, 20, 30] && lateValues == [20, 30], "subject live+replay")
        check(postCompleteValues.isEmpty && postCompleted, "subject does not replay value after completion")

        let passthrough = PassthroughSubject<String, Never>()
        var holder: WeakHolder? = WeakHolder()
        let weakCanc = passthrough.sink(weakTarget: holder!) { $0.received.append($1) }
        passthrough.send("one")
        check(holder?.received == ["one"], "sink(weakTarget:) delivers")
        holder = nil
        passthrough.send("two")
        weakCanc.cancel()

        let errSubject = PassthroughSubject<Int, Error>()
        var nextOut: Int?
        errSubject.sinkNextOutput { if case .success(let v) = $0 { nextOut = v } }
        errSubject.send(5)
        errSubject.send(6)
        check(nextOut == 5, "sinkNextOutput fires once")

        let asyncGroup = DispatchGroup()
        asyncGroup.enter()
        var asyncFirst = 0
        var asyncBuf = 0
        Task {
            asyncFirst = await Just(123).firstValue()
            for await v in Just(456).rem_bufferedValues {
                asyncBuf = v
                break
            }
            asyncGroup.leave()
        }
        let asyncWait = asyncGroup.wait(timeout: .now() + 5)
        check(asyncWait == .success && asyncFirst == 123 && asyncBuf == 456, "firstValue + rem_bufferedValues")

        // 5. Stdlib, Foundation, CoreLocation, Accounts, ReminderKit extensions
        check(CharacterSet.hashtagTokenPrefixCharacters.contains("#"), "hashtagTokenPrefixCharacters")
        check(CharacterSet.hashtagTokenAllowedCharacters.contains("a"), "hashtagTokenAllowedCharacters")
        check(URL(string: "https://www.Example.COM/path")?.domain == "example.com", "URL.domain strips www.")
        check(URL(string: "https://www.com")?.domain == "www.com", "URL.domain preserves www.com")
        check(URL(string: "file:///tmp/a")?.domain == nil, "URL.domain nil without host")
        var comps = DateComponents()
        comps.year = 2026; comps.month = 6; comps.day = 15; comps.hour = 12; comps.minute = 0
        let midDay = Calendar.current.date(from: comps)!
        check(midDay.startOfDay <= midDay && midDay <= midDay.endOfDay, "Date startOfDay/endOfDay deterministic")
        check(Date.referenceDate == Date(timeIntervalSinceReferenceDate: 0), "Date.referenceDate")
        check("work".addingHashtagPrefix() == "#work" && "#work".addingHashtagPrefix() == "#work", "addingHashtagPrefix")
        check("Café".foldedStringForWriting(locale: Locale(identifier: "en_US")) == "cafe", "foldedStringForWriting")
        check("##tag##".trimmingUnicodeScalars(in: .hashtagTokenPrefixCharacters) == "tag", "trimmingUnicodeScalars")
        check(true.yesno == "YES" && false.yesno == "NO", "Bool.yesno")
        let nilInt: Int? = nil
        check(nilInt.descriptionOrNil == "<nil>" && Optional(7).descriptionOrNil == "7", "Optional.descriptionOrNil")
        check((try? Optional(9).tryUnwrap("x")) == 9 && (try? nilInt.tryUnwrap("missing")) == nil, "Optional.tryUnwrap")
        check([42].single == 42 && [1, 2].single == nil && ([Int]()).single == nil, "Collection.single")
        check((["a": 1, "b": nil, "c": 3] as [String: Int?]).removingNils() == ["a": 1, "c": 3], "Dictionary.removingNils")
        var d1 = ["a": 1, "b": 2]
        check(d1.merging(takingValuesIn: ["b": 20, "c": 30]) == ["a": 1, "b": 20, "c": 30], "Dictionary.merging")
        d1.merge(takingValuesIn: ["b": 99])
        check(d1["b"] == 99, "Dictionary.merge")
        check([1, nil, 2, nil, 3].removingNils() == [1, 2, 3], "Sequence.removingNils")
        check(["1", "x", "2", "1"].compactMapToSet { Int($0) } == Set([1, 2]), "compactMapToSet")
        check(["1", "2"].completeCompactMap { Int($0) } == [1, 2] && ["1", "x"].completeCompactMap { Int($0) } == nil, "completeCompactMap")
        check(["aa", "b", "cc", "d"].unique { $0.count } == ["aa", "b"], "Sequence.unique(by:)")
        check(["x", "2", "3"].firstMap { Int($0) } == 2 && [1, 2, 2].mapToSet { $0 * 10 } == Set([10, 20]), "firstMap+mapToSet")
        check([1, 2, 3, 4].filterToSet { $0 % 2 == 0 } == Set([2, 4]) && [3, 1, 3, 2, 1].unique() == [3, 1, 2], "filterToSet+unique")

        let remErr: NSError = NSError(domain: REMErrorDomain, code: REMErrorCodeObjectNotFound.rawValue, userInfo: nil)
        check(remErr.isREMError(withErrorCode: REMErrorCodeObjectNotFound) && !remErr.isREMError(withErrorCode: REMErrorCodeInternalError), "Error.isREMError")
        check(!remErr.rem_errorDescription.isEmpty, "Error.rem_errorDescription")

        let regA = TestRegion(lat: 37.7749, lon: -122.4194, radius: 500)
        let regB = TestRegion(lat: 37.7750, lon: -122.4194, radius: 500)
        let regC = TestRegion(lat: 40.7128, lon: -74.0060, radius: 500)
        let regBad = TestRegion(lat: -180.0, lon: -180.0, radius: 500)
        check(regA.overlaps(regB) && !regA.overlaps(regC) && !regA.overlaps(regBad), "CLCircularRegion.overlaps")

        let acct = ACAccount()
        check(!acct.rem_loggableDescription.isEmpty && acct.rem_childCalDAVAccountEnabledForReminders == nil, "ACAccount helpers")
        check(ACAccountStore().rem_migrationSets().isEmpty, "ACAccountStore.rem_migrationSets")
        check(REMLocalizedTimeOfDayMorning.creationHour == 9 && REMLocalizedTimeOfDayEvening.creationHour == 18, "REMLocalizedTimeOfDay.creationHour")

        // 6. Features, TimeOfDay, Grocery, Analytics, GenerativeModels, AsyncOperationManager, Contacts, Notifications
        let flagKey = "REMFeatureFlag.reportAConcern"
        UserDefaults.standard.removeObject(forKey: flagKey)
        do {
            defer { UserDefaults.standard.removeObject(forKey: flagKey) }
            check(REMFeatureFlags.urgentAlert.isEnabled && !REMFeatureFlags.reportAConcern.isEnabled, "REMFeatureFlags defaults")
            UserDefaults.standard.set(true, forKey: flagKey)
            check(REMFeatureFlags.reportAConcern.isEnabled, "REMFeatureFlags override")
        }
        check(!REMTimeOfDay.morning.localizedTimeRangeString.isEmpty, "REMTimeOfDay.localizedTimeRangeString")
        check(REMGroceryLanguage.groceryLanguage(fromModelBaseLocaleID: " en_US ").uiLocale == "en_US", "REMGroceryLanguage lookup+trim")
        check(REMGroceryLanguage.groceryLanguage(fromModelBaseLocaleID: nil) == REMGroceryLanguage.None, "REMGroceryLanguage None")
        check((try? REMGroceryDummyModel.isSupported(localeIdentifier: "en-US")) == true, "REMGroceryDummyModel supported")
        check((try? REMGroceryDummyModel.modelBaseLocale(for: "fr-CA")) == "fr_FR", "REMGroceryDummyModel base locale")
        _ = try? REMGroceryDataView.fetchSecondaryGroceryLocale(store: REMStore(), modelBaseLocaleConversion: true)
        REMAnalyticsManager.shared.post(event: .appBecameActive)
        REMAnalyticsManager.shared.post(event: .userOperation(.createReminder, nil, nil, nil))
        REMAnalyticsManager.shared.post(event: .openListUserOperation(.smartList(.today), nil, nil, nil))
        REMAnalyticsManager.shared.post(event: .createListUserOperation(.groceryList, nil, nil, nil))
        Analytics.postEvent("test", payload: nil, duration: 0.1)
        check(!REMGenerativeModelsAvailabilityManager.shared.supportsFeature(.autoCategorization), "GenerativeModels availability")

        let opDone = DispatchSemaphore(value: 0)
        let opPromiseSem = DispatchSemaphore(value: 0)
        var opCount = 0
        var failAttempts = 0
        var opPromiseResult = 0
        let opMgr = REMAsyncOperationManager<TestOpParams, Int>(
            queue: zalgo,
            backgroundQueue: DispatchQueue.global(),
            syncPerformOperationFunc: { params in
                if params.cacheKey == "fail-once" {
                    failAttempts += 1
                    return failAttempts == 1 ? .failure(PromiseError.cancelled) : .success(99)
                }
                opCount += 1
                return .success(params.cacheKey.count)
            },
            operationDidFinish: { _, _ in opDone.signal() }
        )
        let st1 = opMgr.operationStateStartingIfNeeded(for: TestOpParams(cacheKey: "hello"))
        if case .running(let p) = st1 {
            _ = p.then(on: zalgo) { v in opPromiseResult = v; opPromiseSem.signal() }
        } else {
            check(false, "expected running")
        }
        check(opDone.wait(timeout: .now() + 5) == .success && opPromiseSem.wait(timeout: .now() + 5) == .success && opPromiseResult == 5, "REMAsyncOperationManager running promise resolves")
        if case .succeeded(let v) = opMgr.operationStateStartingIfNeeded(for: TestOpParams(cacheKey: "hello")) {
            check(v == 5 && opCount == 1, "REMAsyncOperationManager caches succeeded")
        } else {
            check(false, "expected cached succeeded")
        }
        _ = opMgr.operationStateStartingIfNeeded(for: TestOpParams(cacheKey: "fail-once"))
        check(opDone.wait(timeout: .now() + 5) == .success, "REMAsyncOperationManager first fail-once finishes")
        let retryState = opMgr.operationStateStartingIfNeeded(for: TestOpParams(cacheKey: "fail-once"))
        var retryVal = 0
        let retrySem = DispatchSemaphore(value: 0)
        if case .running(let rp) = retryState {
            _ = rp.then(on: zalgo) { v in retryVal = v; retrySem.signal() }
        }
        check(opDone.wait(timeout: .now() + 5) == .success && retrySem.wait(timeout: .now() + 5) == .success && retryVal == 99, "REMAsyncOperationManager retries after failure")

        _ = REMContactsProvider(contactStoreCreator: { CNContactStore() }, queue: .main, backgroundQueue: .global()) as REMContactsProviderType
        check(!RDUserNotificationAction.declineAssignment.rawValue.isEmpty, "RDUserNotificationAction rawValue")
        let unContent = UNMutableNotificationContent()
        unContent.categoryIdentifier = "beforeFirstUnlock"
        if case .beforeFirstUnlock? = RDUserNotificationType(notificationContent: unContent) {
            check(true, "RDUserNotificationType init(notificationContent:)")
        } else {
            check(false, "RDUserNotificationType init failed")
        }

        // 7. Codable, Hashtags, Elector, Picker, NavigationSpecifier, SharedItemSpecifier
        let oid = REMObjectID()
        let oidCodable = oid.codable
        check(oidCodable == oid.codable, "REMObjectID.codable deterministic")
        let decodedOID = (try? JSONEncoder().encode(oidCodable)).flatMap { try? JSONDecoder().decode(REMObjectID_Codable.self, from: $0) }
        check(decodedOID == oidCodable, "REMObjectID_Codable JSON roundtrip")
        _ = REMReminder().codable

        let specA = REMHashtagLabelSpecifier.labels(Set(["work", "urgent"]))
        check(!specA.isEmpty && REMHashtagLabelSpecifier.empty.isEmpty && specA == .labels(Set(["work", "urgent"]), Set(), .and), "REMHashtagLabelSpecifier")
        let colA = REMHashtagLabelCollection(labels: ["beta", "alpha", "beta"])
        let colB = REMHashtagLabelCollection(labels: ["gamma", "beta"])
        check(colA.labels == ["alpha", "beta"] && colA.union(colB).labels == ["alpha", "beta", "gamma"], "REMHashtagLabelCollection union")
        check(colA.subtracting(colB).labels == ["alpha"] && colA.isDisjoint(with: REMHashtagLabelCollection(labels: ["delta"])), "REMHashtagLabelCollection set ops")
        check(REMHashtagLabelCollection(labels: ["work", "Work"]) == REMHashtagLabelCollection(labels: ["Work", "work"]), "REMHashtagLabelCollection mixed-case total order")
        let excluded: REMSuggestedAttributesElector.ExcludedAttributes = [.lists, .dueDates]
        check(excluded.contains(.lists) && !excluded.contains(.nonAssignableLists), "ExcludedAttributes")
        _ = REMListPickerDataView.PickerMode.specificAccount(oidCodable)

        let tmplUUID = UUID()
        let tmplURL = URL(string: "https://www.icloud.com/reminders/template/\(tmplUUID.uuidString)?name=Groceries")!
        if let sharedSpec = try? REMiCloudSharedItemSpecifier(url: tmplURL),
           case .publicTemplate(let tmpl)? = REMNavigationSpecifier(sharedSpec.navigationSpecifier.url) {
            check(tmpl.uuid == tmplUUID && tmpl.name == "Groceries", "SharedItem + NavigationSpecifier roundtrip")
        } else {
            check(false, "SharedItem + NavigationSpecifier roundtrip failed")
        }
        if case .search(.showContents(let q))? = REMNavigationSpecifier(REMNavigationSpecifier.search(.showContents("milk")).url) {
            check(q == "milk", "NavigationSpecifier search roundtrip")
        } else {
            check(false, "NavigationSpecifier search roundtrip failed")
        }
        check(REMNavigationSpecifier(URL(string: "x-apple-reminderkit://newlist/grocery")!) != nil, "NavigationSpecifier case-insensitive host")
        check(REMNavigationSpecifier(URL(string: "x-apple-reminderkit://newlist/bogus")!) == nil, "NavigationSpecifier rejects unknown newList path")
        check(REMNavigationSpecifier.CommonListPathSpecifier(listPathSpecifier: .showContents) != nil && REMNavigationSpecifier.CommonListPathSpecifier(listPathSpecifier: .showInAccount) == nil, "CommonListPathSpecifier(listPathSpecifier:)")
        check(REMNavigationSpecifier.CommonListPathSpecifier(smartListPathSpecifier: .newReminder) != nil && REMNavigationSpecifier.CommonListPathSpecifier(smartListPathSpecifier: .showInAccountsList) == nil, "CommonListPathSpecifier(smartListPathSpecifier:)")
        let _: REMNavigationSpecifier.ReminderPathSpecifier = .showInList

        if failed == 0 {
            print("PASS: ReminderKitInternal Wave 1A (\(passed) checks)")
            exit(0)
        } else {
            print("FAILED: \(failed) of \(passed + failed) checks")
            exit(1)
        }
    }
}
