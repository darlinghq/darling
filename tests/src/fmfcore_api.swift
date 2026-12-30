// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Contacts
import CoreLocation
import Darwin
import FMFCore
import FMFCoreShims
import FindMyLocate
import Foundation

private var passed = 0
private var failed = 0

private func check(_ cond: @autoclosure () -> Bool, _ name: String) {
    if cond() {
        passed += 1
    } else {
        print("FAIL: \(name)")
        failed += 1
    }
}

private struct MockImageRequest: FMImageCacheRequest {
    let fileName: String
    var debugDescription: String { "MockImageRequest(\(fileName))" }
}

private final class MockImageOperation: FMImageCacheOperation {
    typealias Request = MockImageRequest
    static var failNext = false
    static var deferCompletion = false
    static var pendingCompletion: (() -> Void)?
    static var deinitCount = 0

    init(request: MockImageRequest, completion: @escaping (Result<Data, Error>) -> Void) {
        let shouldFail = Self.failNext
        let fire: () -> Void = {
            if shouldFail {
                completion(.failure(FMImageCacheError.unknownError))
            } else {
                completion(.success(Data("IMG:\(request.fileName)".utf8)))
            }
        }
        if Self.deferCompletion {
            Self.pendingCompletion = fire
        } else {
            fire()
        }
    }

    deinit {
        Self.deinitCount += 1
    }
}

private final class TrackingCache: FMImageCache<MockImageRequest, MockImageOperation, String> {
    var forwardedCount = 0
    override func forwardToDelegate(request: MockImageRequest, result: Result<String, Error>) {
        forwardedCount += 1
    }
}

private final class RecordingDelegate: FMFManagerDelegate {
    var initialized = false
    var firstFetchCompleted = false
    var receivedPrefs: FMFPreferences?
    var receivedAlertsCount = 0
    var receivedFriendsCount = -1
    var receivedURL: URL?
    var receivedMeDevice: String?
    var receivedLabelledCount = -1

    func fmfManager(_ manager: FMFManager, didReceive devices: [FMFDevice], fromServer: Bool) {}
    func fmfManager(_ manager: FMFManager, didReceive friends: [FMFFriend], fromServer: Bool) {
        receivedFriendsCount = friends.count
    }
    func fmfManager(_ manager: FMFManager, didReceive urlInfo: FMFActionURLInfo?, for url: URL) {
        receivedURL = url
    }
    func fmfManager(_ manager: FMFManager, didReceive myLocation: FMFLocation?) {}
    func fmfManager(_ manager: FMFManager, didReceive preferences: FMFPreferences) {
        receivedPrefs = preferences
    }
    func fmfManager(_ manager: FMFManager, didReceive alert: FMFAlert) {}
    func fmfManager(_ manager: FMFManager, didReceive myInfo: FMFMyInfo) {}
    func fmfManager(_ manager: FMFManager, didReceive locations: [FMFLocation]) {}
    func fmfManager(_ manager: FMFManager, didReceive locationAlerts: [FMFLocationAlert]) {
        receivedAlertsCount = locationAlerts.count
    }
    func fmfManager(_ manager: FMFManager, didReceive labelledLocations: [FMFLabelledLocation]) {
        receivedLabelledCount = labelledLocations.count
    }
    func fmfManager(_ manager: FMFManager, meDeviceChanged deviceId: String?) {
        receivedMeDevice = deviceId
    }
    func fmfManager(_ manager: FMFManager, initializationDidFail error: Error?) {}
    func fmfManager(_ manager: FMFManager, friendsOperationsRestrictionChanged restricted: Bool) {}
    func fmfManagerDidInitialize(_ manager: FMFManager) { initialized = true }
    func fmfManagerDidCompleteFirstFetch(_ manager: FMFManager) { firstFetchCompleted = true }
}

private final class DefaultDelegateOnly: FMFManagerDelegate {
    func fmfManager(_ manager: FMFManager, didReceive devices: [FMFDevice], fromServer: Bool) {}
    func fmfManager(_ manager: FMFManager, didReceive friends: [FMFFriend], fromServer: Bool) {}
    func fmfManager(_ manager: FMFManager, didReceive urlInfo: FMFActionURLInfo?, for url: URL) {}
    func fmfManager(_ manager: FMFManager, didReceive myLocation: FMFLocation?) {}
    func fmfManager(_ manager: FMFManager, didReceive preferences: FMFPreferences) {}
    func fmfManager(_ manager: FMFManager, didReceive alert: FMFAlert) {}
    func fmfManager(_ manager: FMFManager, didReceive myInfo: FMFMyInfo) {}
    func fmfManager(_ manager: FMFManager, didReceive locations: [FMFLocation]) {}
    func fmfManager(_ manager: FMFManager, didReceive locationAlerts: [FMFLocationAlert]) {}
    func fmfManager(_ manager: FMFManager, meDeviceChanged deviceId: String?) {}
    func fmfManager(_ manager: FMFManager, initializationDidFail error: Error?) {}
    func fmfManager(_ manager: FMFManager, friendsOperationsRestrictionChanged restricted: Bool) {}
    func fmfManagerDidInitialize(_ manager: FMFManager) {}
}

@main
struct FMFCoreAPITest {
    static func main() {
        // 1. Constants, global configs, enums, FMSystemInfo extension
        check(!FMFCorePreferenceDomain.isEmpty && !FMTabInfoTimeSpent.isEmpty && !FMTabInfoCurrentTab.isEmpty && !FMTabInfoLastVisited.isEmpty, "global string constants")
        let cfgDbl: Double = FMFGlobalConfig(.liveAnimationInterval, fallback: 5.0)
        let cfgInt: Int = FMFWaldoGlobalConfig(.peopleFindingNearbyDistance, fallback: 100)
        let cfgStr: String = FMFDimplekeyGlobalConfig(.fenceSetupLink, fallback: "https://example.com")
        check(cfgDbl == 5.0 && cfgInt == 100 && cfgStr == "https://example.com", "FMFGlobalConfig fallbacks")
        check(!FMDemoManager.peopleDemoEnabled && !FMSystemInfo.isKoreaSKU(), "demo + Korea SKU defaults")
        check(FMFActionStatus.success.rawValue != FMFActionStatus.error.rawValue && FMFActionsError.maxLabels != .unavailableInDemoMode, "status/error enums")
        check(!FMWindowStatePrefKeys.windowVisible.rawValue.isEmpty && FMWindowStatePrefKeys.windowVisible != .frontMostWindow, "FMWindowStatePrefKeys")
        check(FMFConfig(maxNotifyMeFences: -3).maxNotifyMeFences == 0 && FMFConfig().maxNotifyMeFences > 0, "FMFConfig guard")

        let rel: FMFRelationshipType = [.followsMyLocation, .sharesLocationWithMe]
        check(rel.contains(.followsMyLocation) && !rel.contains(.willFollowMyLocation) && FMFRelationshipType.none.isEmpty, "FMFRelationshipType OptionSet")

        let tabDefault = InitialTabInfo()
        let tabCustom = InitialTabInfo(lastVisitedTimes: [1.0], currentTab: [2.0], timeSpent: [3.0])
        check(tabDefault.lastVisitedTimes.isEmpty && tabCustom.timeSpent == [3.0], "InitialTabInfo")

        // 2. Schedule, Address, Label, Location
        var sched = FMFSchedule()
        sched.daysOfWeek = [.monday, .wednesday, .friday]
        sched.startHour = 9
        sched.startMin = 30
        sched.endHour = 17
        sched.endMin = 45
        sched.timeZone = TimeZone(secondsFromGMT: 0)
        check(sched.daysOfWeek.contains(.monday) && !sched.daysOfWeek.contains(.sunday) && sched.startHour == 9 && sched.endMin == 45, "FMFSchedule")
        check(FMFSchedule.DaysOfWeek.none.isEmpty && FMFSchedule.DaysOfWeek.saturday != .tuesday, "FMFSchedule.DaysOfWeek")

        let mutPostal = CNMutablePostalAddress()
        mutPostal.street = "1 Infinite Loop"
        mutPostal.city = "Cupertino"
        mutPostal.state = "CA"
        mutPostal.postalCode = "95014"
        mutPostal.country = "US"
        let lines = FMFAddress.formattedAddressLines(for: mutPostal)
        check(lines?.count == 3 && lines?.first == "1 Infinite Loop", "FMFAddress.formattedAddressLines")
        let emptyPostal = CNPostalAddress()
        check(FMFAddress.formattedAddressLines(for: emptyPostal) == nil, "FMFAddress empty postal nil")
        let addr = FMFAddress(from: CLPlacemark())
        check(addr == addr && addr.levelType == .country, "FMFAddress(from: CLPlacemark)")

        check(FMFLabel(value: nil, labelSaveType: .custom, labelSourceType: nil) == nil && FMFLabel(value: "", labelSaveType: .custom, labelSourceType: nil) == nil, "FMFLabel nil/empty failable")
        let homeLbl = FMFLabel(value: "Home", labelSaveType: .custom, labelSourceType: .premises)!
        check(homeLbl.localizedValue == "Home" && FMFLabel.defaultLabels(includingOther: false).count == 4 && FMFLabel.defaultLabels(includingOther: true).count == 5, "FMFLabel defaults")
        check(FMFLabel.defaultLabelFor(localizedLabel: "work") == .work && FMFLabel.defaultLabelFor(localizedLabel: "unknown") == nil, "FMFLabel.defaultLabelFor")
        check(FMFDefaultLabel(rawValue: "Gym") == .gym && FMFDefaultLabel.school.localizedLabel == "School", "FMFDefaultLabel")

        let clLoc = CLLocation(latitude: 37.33, longitude: -122.03)!
        let untypedLbl = FMFLabel(value: "Custom", labelSaveType: .custom, labelSourceType: nil)!
        let labelled = FMFLabelledLocation(label: homeLbl, userId: "u1", latitude: 37.33, longitude: -122.03)
        let labelledUntyped = FMFLabelledLocation(label: untypedLbl, userId: "u1", latitude: 37.33, longitude: -122.03)
        let loc = FMFLocation(from: clLoc, address: addr, label: homeLbl, labels: [labelled, labelledUntyped])
        check(loc == loc && loc.location === clLoc && loc.label == homeLbl && loc.labels(with: .premises) == [homeLbl] && loc.locationSource == .legacy, "FMFLocation labels(with:) excludes nil sourceType")

        // 3. Friend, Contact, Device, MyInfo, Preferences, LocationAlert, Alert
        let contact = FMFContact(displayName: "Jane", storeUUID: "s1")
        let dev = FMFDevice(identifier: "d1", name: "Laptop", autoMeCapable: true)
        let myInfo = FMFMyInfo(deviceId: "d1", meDeviceId: "d1", emails: ["a@example.com"])
        let prefs1 = FMFPreferences(hideLocation: false, primaryEmail: "a@example.com", allowFriendRequests: true)
        let prefs2 = FMFPreferences(prefs: prefs1, allowFriendRequests: false)
        check(contact.displayName == "Jane" && dev.autoMeCapable && myInfo.emails.count == 1 && !prefs2.allowFriendRequests && prefs2.primaryEmail == "a@example.com", "Contact/Device/MyInfo/Prefs")

        let alertBase = FMFLocationAlert(identifier: "a1", friendId: "f1", location: loc, address: "Cupertino", label: homeLbl, radius: 150, locationAlertTarget: .alertMe, triggerType: .arriving, isOn: true, repeating: false, schedule: sched)
        let alertEmptyLbl = FMFLocationAlert(
            locationAlert: alertBase, location: nil, radius: nil, address: nil, label: "",
            triggerType: nil, isOn: nil, repeating: nil, schedule: nil,
            phoneNumbers: ["555"], emails: ["e@example.com"], ckRecordName: "ck1",
            ckRecordZoneOwnerName: nil, acceptanceStatus: nil, muteEndDate: nil
        )
        check(alertEmptyLbl.label == homeLbl && alertEmptyLbl.displayLabel == homeLbl.value && alertEmptyLbl != alertBase, "FMFLocationAlert empty label + == checks emails/phoneNumbers/ckRecordName")
        let alertUpdated = FMFLocationAlert(
            locationAlert: alertBase, location: clLoc, radius: 300, address: addr, label: "Work",
            triggerType: .leaving, isOn: false, repeating: true, schedule: sched,
            phoneNumbers: ["555"], emails: ["b@example.com"], ckRecordName: "rec1",
            ckRecordZoneOwnerName: "owner1", acceptanceStatus: .accepted, muteEndDate: nil
        )
        check(alertBase != alertUpdated && alertUpdated.radius == 300 && alertUpdated.triggerType == .leaving && !alertUpdated.isOn && alertUpdated.repeating && alertUpdated.acceptanceStatus == .accepted, "FMFLocationAlert update init")
        _ = alertUpdated.fence

        let friend = FMFFriend(identifier: "f1", name: "Alex", properName: "Alex Smith", shortName: "Al", contact: contact, contactHandles: ["a@example.com"], location: loc, relationshipType: rel, favoriteOrder: 1, pendingUpdateReason: .respondToInvite(accepted: true), locationAlertsOnMe: [alertBase])
        let friendSet: Set<FMFFriend> = [friend]
        check(friend == friend && friendSet.contains(friend) && friend.contactHandles.contains("a@example.com"), "FMFFriend Equatable/Hashable")

        var okURL: URL?
        var cancelURL: URL?
        let fmfAlert = FMFAlert(alertType: .networkIssue, title: "Offline", message: "Check network", okButtonLabel: "OK", cancelButtonLabel: "Cancel", okButtonURL: URL(string: "https://example.com/ok"), cancelButtonURL: URL(string: "https://example.com/cancel"))
        fmfAlert.handleOkAction { okURL = $0 }
        fmfAlert.handleCancelAction { cancelURL = $0 }
        check(fmfAlert.alertType == .networkIssue && okURL?.absoluteString == "https://example.com/ok" && cancelURL?.absoluteString == "https://example.com/cancel", "FMFAlert handlers")

        // 4. Actions, ContactsController, Helper, Shifter, ImageCache, FMFManager
        check(FMFRemoveLabelsAction(labels: []) == nil && FMFRemoveLabelsAction(labels: ["Home"]) != nil, "FMFRemoveLabelsAction failable")
        let shareAct = FMFShareLocationAction(handles: ["a@example.com"], friendId: "f1", duration: .oneHour)
        check(shareAct.duration == .oneHour && shareAct.handles == ["a@example.com"], "FMFShareLocationAction with FindMyLocate.FriendshipExpiration")
        for badRadius in [-10.0, Double.nan, Double.infinity] {
            var threw = false
            do {
                _ = try FMFAddLocationAlertAction(friendId: "f1", followerIds: nil, emails: nil, phoneNumbers: nil, location: loc, address: nil, label: "Gym", addressType: .custom, radius: badRadius, locationAlertTarget: .alertMe, triggerType: .arriving, repeating: false, schedule: nil, ckRecordName: nil, ckRecordZoneOwnerName: nil, acceptanceStatus: nil)
            } catch {
                threw = true
            }
            check(threw, "FMFAddLocationAlertAction rejects radius \(badRadius)")
        }

        let addAlertAct = try! FMFAddLocationAlertAction(friendId: "f1", followerIds: nil, emails: nil, phoneNumbers: nil, location: loc, address: "1 Infinite Loop", label: "Work", addressType: .labelledLocation, radius: 200, locationAlertTarget: .alertFriends, triggerType: .arriving, repeating: true, schedule: sched, ckRecordName: nil, ckRecordZoneOwnerName: nil, acceptanceStatus: .pending)
        check(addAlertAct.locationAlert.setByMe && addAlertAct.locationAlert.setOnMe, "FMFAddLocationAlertAction setByMe/setOnMe")
        let updAlertAct = FMFUpdateLocationAlertAction(locationAlert: addAlertAct.locationAlert, location: clLoc, radius: 250, address: addr, label: nil, triggerType: .scheduled, isOn: true, repeating: false, phoneNumbers: nil, emails: nil, schedule: nil, ckRecordName: nil, ckRecordZoneOwnerName: nil, acceptanceStatus: .accepted)
        let remAlertAct = FMFRemoveLocationAlertAction(locationAlert: updAlertAct.locationAlert)
        _ = FMFNotNowAction(friend: friend)
        _ = FMFMuteFencesAction(friendId: "f1", endDate: nil)
        _ = FMFAskToFollowAction(friend: friend)
        let setFavAct = FMFSetFavoriteAction(friend: friend, order: 2)
        _ = FMFStopSharingAction(friend: friend)
        let addLblAct = FMFAddUpdateLabelAction(locationToLabel: loc, label: "Office")
        let remLblAct = FMFRemoveLabelsAction(labels: ["Office"])!
        let updMeAct = FMFUpdateMeDeviceAction(meDevice: dev)
        _ = FMFRespondToInviteAction(friendId: "f1", accepted: true)

        check(FMFCoreHelper.displayName(for: CNContact()) == "" && FMFCoreHelper.contact(for: "x", keysToFetch: nil) == nil, "FMFCoreHelper")
        let contactsCtrl = FMFContactsDataController(isSnapshotMode: true)
        check(contactsCtrl.searchInStore(handle: "a", keysToFetch: nil)?.isEmpty == true && contactsCtrl.fetchMeContact(handles: ["me@example.com"], keysToFetch: nil).1 == "me@example.com", "FMFContactsDataController")

        let shiftReq = FMLocationShiftingRequest(identifier: "r1", location: clLoc)
        var shiftedCount = 0
        FMLocationShifter().shift(requests: [shiftReq]) { shiftedCount = $0.count }
        check(shiftReq.location === clLoc && shiftedCount == 1, "FMLocationShifter")

        let imgCache = TrackingCache { data in String(data: data, encoding: .utf8) }
        let req = MockImageRequest(fileName: "avatar.png")
        var loadedStr: String?
        let miss = imgCache.cachedImage(for: req) { if case .success(let s) = $0 { loadedStr = s } }
        let hit = imgCache.cachedImage(for: req, completion: nil)
        check(miss == nil && loadedStr == "IMG:avatar.png" && hit == "IMG:avatar.png" && !imgCache.cacheRoot.path.isEmpty, "FMImageCache miss->store->hit")

        let preloadReq = MockImageRequest(fileName: "pre.png")
        imgCache.preload(requests: [preloadReq])
        check(imgCache.cachedImage(for: preloadReq, completion: nil) == "IMG:pre.png", "FMImageCache preload populates cache")

        MockImageOperation.failNext = true
        var opFailed = false
        _ = imgCache.cachedImage(for: MockImageRequest(fileName: "err.png")) { if case .failure = $0 { opFailed = true } }
        MockImageOperation.failNext = false
        check(opFailed, "FMImageCache forwards operation failure")

        let nilConvCache = TrackingCache { _ in nil }
        var convFailed = false
        _ = nilConvCache.cachedImage(for: MockImageRequest(fileName: "bad.png")) { if case .failure(let e) = $0, (e as? FMImageCacheError) == .unknownError { convFailed = true } }
        check(convFailed, "FMImageCache nil converter emits unknownError")

        MockImageOperation.deferCompletion = true
        MockImageOperation.deinitCount = 0
        var asyncStr: String?
        let asyncReq = MockImageRequest(fileName: "async.png")
        _ = imgCache.cachedImage(for: asyncReq) { if case .success(let s) = $0 { asyncStr = s } }
        let retainedBeforeFinish = (MockImageOperation.deinitCount == 0)
        MockImageOperation.pendingCompletion?()
        MockImageOperation.pendingCompletion = nil
        MockImageOperation.deferCompletion = false
        check(retainedBeforeFinish && asyncStr == "IMG:async.png" && imgCache.cachedImage(for: asyncReq, completion: nil) == "IMG:async.png", "FMImageCache retains async operation until completion")

        let mgr = FMFManager(configuration: .default, tabInfo: tabCustom)
        let del = RecordingDelegate()
        mgr.delegate = del
        mgr.friends = [friend]
        mgr.initialize()
        mgr.startRefreshing()
        mgr.startLiveLocation(for: friend, clientApp: "Test")
        mgr.updateLastActiveTimestamp()
        check(mgr.isInitialized && del.initialized && del.firstFetchCompleted && mgr.unshiftedLocation(for: friend) == loc, "FMFManager lifecycle")

        let defDel = DefaultDelegateOnly()
        check(defDel.fmfManager(mgr, friendsToShallowLocate: [friend]).count == 1, "FMFManagerDelegate default impl")
        defDel.fmfManager(mgr, didReceive: [labelled])
        defDel.fmfManager(mgr, legacyFallbackFriendIdentifiers: ["f1"], didFallback: true)
        defDel.fmfManagerDidCompleteFirstFetch(mgr)

        var statuses: [FMFActionStatus] = []
        mgr.perform(action: FMFUpdatePrefsAction(prefs: prefs2)) { st, _ in statuses.append(st) }
        mgr.perform(action: FMFShowHideLocationAction(hideLocation: true)) { st, _ in statuses.append(st) }
        mgr.perform(action: addAlertAct) { st, _ in statuses.append(st) }
        mgr.perform(action: updAlertAct) { st, _ in statuses.append(st) }
        check(mgr.preferences?.hideLocation == true && del.receivedAlertsCount == 1 && mgr.locationAlerts?.first?.radius == 250, "FMFManager perform add/update alert/prefs")
        let nilIdA = FMFLocationAlert(identifier: nil, friendId: "f1", radius: 100)
        let nilIdB = FMFLocationAlert(identifier: nil, friendId: "f2", radius: 200)
        mgr.locationAlerts = (mgr.locationAlerts ?? []) + [nilIdA, nilIdB]
        mgr.perform(action: FMFRemoveLocationAlertAction(locationAlert: nilIdA)) { st, _ in statuses.append(st) }
        check(mgr.locationAlerts?.count == 2 && mgr.locationAlerts?.contains(nilIdB) == true, "FMFRemoveLocationAlertAction preserves other nil-id alerts")
        mgr.perform(action: remAlertAct) { st, _ in statuses.append(st) }
        mgr.perform(action: updMeAct) { st, _ in statuses.append(st) }
        mgr.perform(action: setFavAct) { st, _ in statuses.append(st) }
        mgr.perform(action: addLblAct) { st, _ in statuses.append(st) }
        check(del.receivedMeDevice == "d1" && mgr.friends.first?.favoriteOrder == 2 && mgr.labels?.contains(where: { $0.value == "Office" }) == true && del.receivedLabelledCount == 1, "FMFManager updateMe/setFavorite/addLabel")
        mgr.perform(action: remLblAct) { st, _ in statuses.append(st) }
        mgr.perform(action: FMFRemoveFriendAction(friend: friend)) { st, _ in statuses.append(st) }
        mgr.perform(action: FMFGetURLInfoAction(url: URL(string: "https://example.com")!)) { st, _ in statuses.append(st) }
        check(statuses.count == 12 && statuses.allSatisfy({ $0 == .success }) && mgr.labels?.isEmpty == true && del.receivedLabelledCount == 0 && del.receivedFriendsCount == 0 && del.receivedURL != nil, "FMFManager perform all actions")
        mgr.stopLiveLocation(for: friend)
        mgr.stopRefreshing()

        // 5. Direct dladdr + dlsym image-ownership verification on FMFCore
        let keySymbols = [
            "$s7FMFCore0A16PreferenceDomainSSvg",
            "$s7FMFCore10FMFAddressV4fromACSo11CLPlacemarkC_tcfC",
            "$s7FMFCore10FMFManagerCMa",
            "$s7FMFCore11FMFLocationV19motionActivityStateSo08SPMotiondE0VSgvg",
            "$s7FMFCore11FMFScheduleV10DaysOfWeekVs9OptionSetAAMc",
            "$s7FMFCore12FMImageCacheCMn",
            "$s7FMFCore16FMFLocationAlertV5fenceSo8FMFFenceCvg",
            "$s7FMFCore18FMFManagerDelegateMp",
            "$s7FMFCore22FMFPendingUpdateReasonO15respondToInviteyACSb_tcACmFWC",
            "$s7FMFCore22FMFShareLocationActionC7handles8friendId8durationACSaySSG_SSSg12FindMyLocate20FriendshipExpirationOtcfc",
            "$s7FMFCore9FMFFriendVSHAAMc",
            "$s7Request7FMFCore21FMImageCacheOperationPTl",
            "$sSo12FMSystemInfoC7FMFCoreE10isKoreaSKUSbyFZ",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), keySymbols[0])
        var handle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            let ok = path.hasSuffix("/FMFCore.framework/Versions/A/FMFCore") || path.hasSuffix("/FMFCore.framework/FMFCore")
            check(ok, "resolved image is FMFCore (\(path))")
            if ok { handle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY) }
        }
        check(handle != nil, "FMFCore framework image loaded")
        if let h = handle {
            defer { dlclose(h) }
            for sym in keySymbols {
                let symAddr = dlsym(h, sym)
                var symInfo = Dl_info()
                check(symAddr != nil && dladdr(symAddr, &symInfo) != 0 && symInfo.dli_fbase == info.dli_fbase, "symbol in FMFCore: \(sym)")
            }
            check(dlsym(h, "__darling_fmfcore_placeholder") == nil, "placeholder symbol hidden at runtime")
        }

        if failed == 0 {
            print("PASS: fmfcore_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: fmfcore_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
