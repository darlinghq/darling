// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import CoreGraphics
import CoreLocation
import FMIPCore
import FMIPCoreShims
import Darwin

private final class SendableFlag: @unchecked Sendable {
    var value = false
}

private var passed = 0
private var failed = 0

private func check(_ condition: Bool, _ name: String) {
    if condition {
        passed += 1
    } else {
        failed += 1
        print("FAIL: \(name)")
    }
}

private final class RecordingDeviceImageCache: FMIPDeviceImageCache<String> {
    var forwardedRequests: [FMIPDeviceImageCacheRequest] = []
    var forwardedSuccesses = 0
    var forwardedFailures = 0

    override func forwardToDelegate(request: FMIPDeviceImageCacheRequest, result: Result<String, Error>) {
        forwardedRequests.append(request)
        switch result {
        case .success: forwardedSuccesses += 1
        case .failure: forwardedFailures += 1
        }
    }
}

private final class MockAuthUIProvider: FMIPAuthenticationUIProvider {
    func authenticationUIProvider(for controller: AKAppleIDAuthenticationController) -> AKAuthenticationUIProvider? {
        _ = controller
        return nil
    }
}

private final class RecordingManagerDelegate: FMIPManagerDelegate {
    var initializedCount = 0
    var refreshCount = 0
    var removedDeviceIDs: [String] = []
    var removedItemIDs: [String] = []
    var unknownUpdateCount = 0
    var safeLocationCounts: [Int] = []
    var shareUpdates = 0

    func fmipManagerDidInitialize(_ manager: FMIPManager) {
        // Re-entrant property read must not deadlock.
        if manager.isInitialized { initializedCount += 1 }
    }

    func fmipManagerRequestLastLocation(_ manager: FMIPManager) { _ = manager }

    func fmipManagerDidRefresh(_ manager: FMIPManager, startDate: Date, endDate: Date, tapContext: [[AnyHashable: Any]]) {
        _ = (manager, startDate, endDate, tapContext)
        refreshCount += 1
    }

    func fmipManager(_ manager: FMIPManager, initializationDidFail error: Error?) { _ = (manager, error) }
    func fmipManager(_ manager: FMIPManager, didReceive alert: FMIPAlert) { _ = (manager, alert) }
    func fmipManager(_ manager: FMIPManager, ownerDidChange owner: FMIPPerson) { _ = (manager, owner) }
    func fmipManager(_ manager: FMIPManager, familyMembersDidChange members: [FMIPPerson]) { _ = (manager, members) }
    func fmipManager(_ manager: FMIPManager, devicesDidChange devices: [FMIPDevice]) { _ = (manager, devices) }
    func fmipManager(_ manager: FMIPManager, deviceDidChange device: FMIPDevice) { _ = (manager, device) }

    func fmipManager(_ manager: FMIPManager, deviceRemoved device: FMIPDevice) {
        _ = manager
        removedDeviceIDs.append(device.identifier)
    }

    func fmipManager(_ manager: FMIPManager, itemsDidChange items: [FMIPItem]) { _ = (manager, items) }
    func fmipManager(_ manager: FMIPManager, itemDidChange item: FMIPItem) { _ = (manager, item) }

    func fmipManager(_ manager: FMIPManager, itemRemoved item: FMIPItem) {
        _ = manager
        removedItemIDs.append(item.identifier)
    }

    func fmipManager(_ manager: FMIPManager, itemGroupsDidChange itemGroups: [FMIPItemGroup]) { _ = (manager, itemGroups) }

    func fmipManager(_ manager: FMIPManager, unknownItemsDidChange unknownItems: [FMIPUnknownItem]) {
        _ = (manager, unknownItems)
        unknownUpdateCount += 1
    }

    func fmipManager(_ manager: FMIPManager, safeLocationsDidChange safeLocations: [FMIPSafeLocation]) {
        _ = manager
        safeLocationCounts.append(safeLocations.count)
    }

    func fmipManager(_ manager: FMIPManager, sharesDidChange shares: [FMIPBeaconShare]) {
        _ = (manager, shares)
        shareUpdates += 1
    }

    func fmipManager(_ manager: FMIPManager, sharingLimitsDidUpdate limits: FMIPBeaconSharingLimits) { _ = (manager, limits) }
    func fmipManager(_ manager: FMIPManager, rangingParametersDidUpdate parameters: FMIPRangingParameters) { _ = (manager, parameters) }
    func fmipManager(_ manager: FMIPManager, separationMonitoringStateDidChange state: FMIPSeparationMonitoringState) { _ = (manager, state) }
    func fmipManager(_ manager: FMIPManager, utAlertStateDidChange state: FMIPUTAlertState) { _ = (manager, state) }
    func fmipManager(_ manager: FMIPManager, serverConfigurationChanged configValue: FMIPConfigValue) { _ = (manager, configValue) }
    func fmipManager(_ manager: FMIPManager, imageVersionChanged version: String) { _ = (manager, version) }
}

@main
struct FMIPCoreAPITest {
    static func main() {
        check(!FMIPCorePreferenceDomain.isEmpty, "FMIPCorePreferenceDomain non-empty")
        check(!FMIPNoItemsKBArticleLink.isEmpty, "FMIPNoItemsKBArticleLink non-empty")
        check(!FMIPDefaultOwnerIdentifier.isEmpty, "FMIPDefaultOwnerIdentifier non-empty")
        check(!FMIPDefaultBeaconOwnerIdentifier.isEmpty, "FMIPDefaultBeaconOwnerIdentifier non-empty")
        check(FMIPOldLocationAgeThresholdInSeconds > 0, "FMIPOldLocationAgeThresholdInSeconds positive")
        check(FMIPItemsTabEnabled == true, "FMIPItemsTabEnabled default true")
        check(FMIPShowLocationSource == false, "FMIPShowLocationSource default false")
        check(FMIPShowCrowdSourcedLocationOnly == false, "FMIPShowCrowdSourcedLocationOnly default false")
        check(FMIPGlobalConfig(.itemsTabEnabled, fallback: true) == true, "FMIPGlobalConfig fallback")
        check(FMUserDefaults.shared.double(for: "nonexistent.fmipcore.key") == nil, "FMUserDefaults missing double is nil")
        check(FMDemoManager.devicesDemoEnabled == false, "FMDemoManager default false")

        var activityRan = false
        FMOSActivity.start("fmipcore-test") { activityRan = true }
        check(activityRan, "FMOSActivity executes block")

        check("user@example.com".isEmail, "String.isEmail valid")
        check(!"not-an-email".isEmail && !"user@..com".isEmail && !"user@a..com".isEmail, "String.isEmail rejects empty labels")
        check(!"<>@b.12".isEmail && !"a@b.!!".isEmail && !" user@example.com ".isEmail, "String.isEmail rejects malformed/whitespace")
        check(String.emailPredicate.predicateFormat?.contains("MATCHES") == true, "String.emailPredicate")
        check("+1 (408) 555-0199".isPhoneNumber, "String.isPhoneNumber valid")
        check(!"abc".isPhoneNumber && !"123+456+789".isPhoneNumber && !"+++++1234567".isPhoneNumber, "String.isPhoneNumber rejects misplaced plus")
        check("hello".characterCount == 5, "String.characterCount")
        check("prefix_body".deletingPrefix("prefix_") == "body" && "other".deletingPrefix("prefix_") == "other", "String.deletingPrefix")

        let beacon = SPUnknownBeacon()
        check(beacon.productId == 0, "SPUnknownBeacon.productId fallback")

        let features: FMIPFeatures = [.isPlaySoundEnabled, .isLostModeEnabled, .isNotifyWhenFoundSupported]
        check(features.contains(.isPlaySoundEnabled) && !features.contains(.isWipeEnabled), "FMIPFeatures OptionSet")
        let devState: FMIPDeviceState = [.isThisDevice, .isMacOS, .isLostModeEnabled]
        check(devState.contains(.isMacOS), "FMIPDeviceState OptionSet")
        let itemState: FMIPItemState = [.isBTConnected, .markLostActive]
        check(itemState.contains(.markLostActive), "FMIPItemState OptionSet")
        let caps: FMItemCapabilities = [.canPlaySound, .canEnableNotifyWhenFound, .canRemove]
        check(caps.contains(.canPlaySound), "FMItemCapabilities OptionSet")

        check(FMIPActionStatus.success.isActionSuccessful && FMIPActionStatus.successPasscodeSetV2.isActionSuccessful, "FMIPActionStatus success")
        check(!FMIPActionStatus.inEarSafetyWarning.isActionSuccessful, "FMIPActionStatus warning")
        check(FMIPItemActionStatus.success.isActionSuccessful && !FMIPItemActionStatus.pending.isActionSuccessful, "FMIPItemActionStatus")

        check(FMIPPartType.standalone < FMIPPartType.leftBud && FMIPPartType.leftBud < FMIPPartType.rightBud, "FMIPPartType ordering")
        check(FMIPPartType.isEqualSortOrder(lhs: .case, rhs: .case), "FMIPPartType.isEqualSortOrder")
        check(FMIPPlaySoundMethod.ble == .ble && FMIPPlaySoundMethod.ble != .classic, "FMIPPlaySoundMethod ==")
        check(FMIPDeviceConnectedStateType.connected == .connected && FMIPBeaconType.localFindable == .localFindable, "Connected/Beacon ==")
        check(FMIPDeviceRepairState.inRepair.rawValue == "inRepair" && FMIPSafeLocationType.home.rawValue == 1, "RepairState/SafeLocationType raw")
        check(FMIPSeparationMonitoringState.enabled.allowsSeparationMonitoringConfiguration && FMIPSeparationMonitoringState.disabled.allowsSeparationMonitoringUI, "SeparationMonitoringState")
        check(FMIPItemActionControllerError.tagInUseRemoveFailed == .tagInUseRemoveFailed, "FMIPItemActionControllerError ==")
        let accErr = FMIPAccessoryError.unknown(error: nil)
        check(!accErr.localizedAlertTitle.isEmpty && !accErr.localizedDescription.isEmpty, "FMIPAccessoryError strings")

        let nestedShareState = FMIPBeaconShareState.accepting(state: .declining(state: .invitationReceived))
        check(nestedShareState.baseState == .invitationReceived && nestedShareState.isActive, "FMIPBeaconShareState baseState & isActive")
        let shareStateSet: Set<FMIPBeaconShareState> = [nestedShareState, .accepting(state: .declining(state: .invitationReceived)), .expired]
        check(shareStateSet.count == 2, "FMIPBeaconShareState Hashable")
        let shareOwned = FMIPBeaconShare(ownerHandle: "owner@example.com", shareeHandle: "friend@example.com", state: .accepted, amOwner: true)
        let shareRecvd = FMIPBeaconShare(ownerHandle: "owner@example.com", shareeHandle: "me@example.com", state: .invitationReceived, amOwner: false)
        check(shareOwned.otherPartyHandle == "friend@example.com" && !shareOwned.requiresResponse, "FMIPBeaconShare owned")
        check(shareRecvd.otherPartyHandle == "owner@example.com" && shareRecvd.requiresResponse, "FMIPBeaconShare received")
        check(FMIPBeaconShare.directionSort(lhs: shareOwned, rhs: shareRecvd), "FMIPBeaconShare.directionSort")

        let netAlert = FMNetworkUtil.relevantNetworkAlert(alertType: .networkIssue)
        check(netAlert.type == .networkIssue && netAlert.title != nil, "FMNetworkUtil.relevantNetworkAlert")

        let b389 = FMIPProductType.b389(info: FMIPB389ProductInformation())
        let zeus = FMIPProductType.zeus(info: FMIPZeusProductInformation())
        let hawkeyeInfo = FMIPHawkeyeProductInformation(identifier: "hk-1", manufacturerName: "Partner", modelName: "Tracker", productIdentifier: 42)
        let hawkeye = FMIPProductType.hawkeye(info: hawkeyeInfo)
        check(b389.isAirTag && b389.isAccessory && !b389.isZeus && zeus.isZeus && zeus.isAccessory, "FMIPProductType flags")
        check(hawkeye.productInformation?.modelName == "Tracker", "FMIPProductType.productInformation")
        check(hawkeyeInfo.assetURL(for: .hero, scale: .x2).absoluteString.contains("hk-1/hero@2x.png"), "FMIPHawkeyeProductInformation.assetURL")

        let clLoc = CLLocation()
        let clPlace = CLPlacemark()
        let fmipLoc = FMIPLocation(location: clLoc, type: .live)
        let safeLoc = FMIPSafeLocation(identifier: "safe-1", label: "Home", location: clLoc, placemark: clPlace)
        check(safeLoc.type == .home && safeLoc.approvalState == .accepted && safeLoc.address == nil, "FMIPSafeLocation empty placemark")
        let sepLoc = FMIPSeparationLocation(location: fmipLoc, address: nil, timestamp: Date())
        let updatedSep = sepLoc.with(address: FMIPAddress(label: "Work", streetName: "Main St"))
        check(updatedSep.address?.label == "Work", "FMIPSeparationLocation.with(address:)")

        let item1 = FMIPItem(identifier: "item-1", name: "Keys", primaryItemPart: true, role: FMIPItemRole(emoji: "K"), productType: b389, partType: .rightBud, capabilities: [.canEnableNotifyWhenFound, .canPlaySound], location: fmipLoc)
        let item2 = FMIPItem(identifier: "item-2", name: "Left", primaryItemPart: true, productType: b389, partType: .leftBud)
        check(item1.canEnableNotifyWhenFound(), "FMIPItem.canEnableNotifyWhenFound")
        let group = FMIPItemGroup(items: [item1, item2])
        check(FMIPItemGroup.primaryPart(group: Set(group.items))?.identifier == "item-2", "FMIPItemGroup.primaryPart deterministic tie-break")
        check(Set([item1, item1, item2]).count == 2 && item1 != item2, "FMIPItem Equatable/Hashable")

        let device = FMIPDevice(identifier: "dev-1", name: "My Mac", category: "Mac", rawModel: "Mac15,3", status: .online, state: devState, features: features, brassStatus: .enabled, location: fmipLoc, itemGroup: group)
        let deviceOther = FMIPDevice(identifier: "dev-2", name: "Other")
        check(device == device && device != deviceOther, "FMIPDevice Equatable")
        check(device.hasLocation && device.isBrassStatusTrue && device.isLostModeActive && device.canEnableNotifyWhenFound(), "FMIPDevice computed props")

        let unknownItem = FMIPUnknownItem(name: "Unknown Tag", productType: b389, alertState: .discovered, unknownBeacon: beacon)
        check(unknownItem.unknownBeacon === beacon && Set([unknownItem, unknownItem]).count == 1, "FMIPUnknownItem beacon & Hashable")

        FMIPAnalytics.sendItemEvent(item: item1)
        FMIPAnalytics.sendDeviceEvent(device: device, primaryPartIdentifier: item2.identifier)
        check(FMIPAnalyticsProductType(item: item1) == .airTag && FMIPAnalyticsProductType(device: device) == .device && FMIPAnalyticsProductType(unknownItem: unknownItem) == .airTag, "FMIPAnalyticsProductType")

        let devCache = RecordingDeviceImageCache { data in String(data: data, encoding: .utf8) }
        let devReqs = FMIPDeviceImageCacheRequest.allRequests(for: device, scale: 2.0)
        check(devReqs.count == 2, "FMIPDeviceImageCacheRequest.allRequests")
        _ = devCache.store(data: Data("img".utf8), for: devReqs[0])
        var cacheHit: String?
        _ = devCache.cachedImage(for: devReqs[0]) { res in if case .success(let val) = res { cacheHit = val } }
        check(cacheHit == "img" && devCache.forwardedSuccesses == 1, "FMIPDeviceImageCache hit & delegate")
        devCache.preload(requests: [devReqs[0], devReqs[0], devReqs[1]])
        check(devCache.forwardedSuccesses == 2 && devCache.forwardedFailures == 1, "FMIPDeviceImageCache preload dedup")
        devCache.purge()
        _ = devCache.cachedImage(for: devReqs[0], completion: nil)
        check(devCache.forwardedFailures == 2, "FMIPDeviceImageCache purge -> miss")

        let itemCache = FMIPItemImageCache<String> { data in String(data: data, encoding: .utf8) }
        let colorSpace = CGColorSpaceCreateDeviceRGB()
        if let cgColor = CGColor(colorSpace: colorSpace, components: [1.0, 0.0, 0.0, 1.0]) {
            let itemReq = FMIPItemImageCacheRequest(emoji: "K", size: .list, scale: 2.0, backgroundColor: cgColor, osVersion: "15.0")
            _ = itemCache.store(data: Data("emoji".utf8), for: itemReq)
            check(itemCache.cachedImage(for: itemReq, completion: nil) == "emoji", "FMIPItemImageCache hit")
        } else {
            check(false, "CGColor creation")
        }

        let geoCache = FMIPReverseGeocodingCache(preferredLocale: .current)
        let workAddr = FMIPAddress(label: "Home", displayAddress: "1 Infinite Loop")
        geoCache.cacheAddress(workAddr, forIdentifier: safeLoc.identifier)
        var resolvedAddr: FMIPAddress?
        geoCache.address(for: safeLoc) { resolvedAddr = $0 }
        check(resolvedAddr?.displayAddress == "1 Infinite Loop", "FMIPReverseGeocodingCache safeLocation")
        var sepAddr: FMIPAddress?
        geoCache.address(for: updatedSep) { sepAddr = $0 }
        check(sepAddr?.label == "Work", "FMIPReverseGeocodingCache separationLocation")

        let discovery = FMIPUnknownAccessoryDiscoveryController()
        var discoveredFired = false
        var lostFired = false
        var finishedCount = 0
        discovery.callbacks.discoveredAccessoriesCallback = { set in discoveredFired = set.contains(unknownItem) }
        discovery.callbacks.lostAccessoriesCallback = { set in lostFired = set.contains(unknownItem) }
        discovery.callbacks.accessoryDiscoveryFinished = { _ in finishedCount += 1 }
        discovery.stopDiscovery(completion: nil)
        check(finishedCount == 0, "stopDiscovery inactive does not fire finished")
        discovery.startDiscovery(completion: nil)
        discovery.updateDiscoveredAccessories([unknownItem])
        check(discoveredFired && discovery.accessory(with: unknownItem.identifier) == unknownItem, "Discovery discover")
        discovery.updateDiscoveredAccessories([])
        check(lostFired && discovery.discoveredAccessories.isEmpty, "Discovery lostAccessoriesCallback")
        discovery.stopDiscovery(completion: nil)
        check(finishedCount == 1, "Discovery stop fires finished once")

        let authProvider = MockAuthUIProvider()
        let config = FMIPManagerConfiguration(enabledSubsystems: .all, preferredLocale: .current, authenticationUIProvider: authProvider, snapshotHandlers: FMIPSnapshotHandlers())
        let manager = FMIPManager(configuration: config, ownerSession: SPOwnerSession())
        let delegate = RecordingManagerDelegate()
        manager.delegate = delegate
        manager.selectedDevice = device
        manager.initialize()
        manager.initialize()
        manager.startRefreshing()
        manager.stopRefreshing()
        check(manager.isInitialized && delegate.initializedCount == 1 && delegate.refreshCount == 1 && manager.selectedDevice?.identifier == "dev-1", "FMIPManager lifecycle & idempotency")

        let shareUUID = UUID()
        if let url1 = URL(string: "findmy://items?action=playSound&id=item-1&partId=p1&sharingUUID=\(shareUUID.uuidString)&manufacturer=Partner") {
            var info1: FMIPURLInfo?
            manager.handle(url: url1) { info, err in check(err == nil, "handle(url1) err"); info1 = info }
            check(info1?.action == .playSound && info1?.identifier == "item-1" && info1?.partIdentifier == "p1" && info1?.sharingUUID == shareUUID && info1?.isPartnerURL == true, "handle(url1) parsed")
        } else { check(false, "url1 construction") }
        if let url2 = URL(string: "findmy://selectDevice?action=&id=&identifier=dev-1&manufacturer=") {
            var info2: FMIPURLInfo?
            manager.handle(url: url2) { info, _ in info2 = info }
            check(info2?.action == .selectDevice && info2?.identifier == "dev-1" && info2?.isPartnerURL == false, "handle(url2) empty query fallback")
        } else { check(false, "url2 construction") }

        let authCtx = AKAppleIDAuthenticationContext()
        let playAction = FMIPPlaySoundDeviceAction(device: device, channels: [.left, .right], safetyWarningConfirmed: true, soundQueueingConfirmed: false, soundMethod: .ble)
        playAction.authenticationContext = authCtx
        check(playAction.authenticationContext === authCtx, "FMIPDeviceAction.authenticationContext")

        // No action reaches a server or device: each completes as a failure and changes nothing.
        func isUnsupported(_ error: Error?) -> Bool {
            guard let error = error as NSError? else { return false }
            return error.domain == NSCocoaErrorDomain && error.code == NSFeatureUnsupportedError
        }
        let shareUpdatesBefore = delegate.shareUpdates
        let unknownUpdatesBefore = delegate.unknownUpdateCount
        let safeUpdatesBefore = delegate.safeLocationCounts.count

        var devFailures = 0
        for action in [playAction, FMIPRemoveDeviceAction(device: device), FMIPCancelEraseAction(device: device)] as [FMIPDeviceAction] {
            manager.perform(action: action) { s, devices, error, _ in
                if s == .error && devices == nil && isUnsupported(error) { devFailures += 1 }
            }
        }
        check(devFailures == 3 && delegate.removedDeviceIDs.isEmpty, "perform(FMIPDeviceAction) fails")

        var itemFailures = 0
        func countFailure(_ status: FMIPItemActionStatus, _ error: Error?) {
            if status == .failed && isUnsupported(error) { itemFailures += 1 }
        }
        manager.perform(action: FMIPRemoveItemAction(item: item1, forced: false)) { s, _, e in countFailure(s, e) }
        manager.perform(action: FMIPRemoveItemGroupAction(itemGroup: group, forced: true)) { s, _, e in countFailure(s, e) }
        manager.perform(action: FMIPIgnoreItemAction(unknownItem: unknownItem, until: SPIgnoreTrackingUntilEndOfDay)) { (s: FMIPItemActionStatus, e: Error?) in countFailure(s, e) }
        manager.perform(action: FMIPPrewarmConnectAction(identifier: "beacon-1")) { s, _, e in countFailure(s, e) }
        check(itemFailures == 4 && delegate.removedItemIDs.isEmpty && delegate.unknownUpdateCount == unknownUpdatesBefore, "perform item actions fail")

        itemFailures = 0
        manager.perform(action: FMIPEditSafeLocationItemAction(safeLocation: safeLoc)) { s, _, e, _ in countFailure(s, e) }
        let safeLoc2 = FMIPSafeLocation(identifier: "safe-2", name: "Office", location: fmipLoc)
        manager.perform(action: FMIPAddMultipleSafeLocationsItemAction(beaconUUIDs: ["b1"], location: safeLoc2, originalIdentifier: "safe-1")) { s, _, e, _ in countFailure(s, e) }
        manager.perform(action: FMIPRemoveMultipleSafeLocationItemsAction(beaconUUIDs: ["b1"], location: safeLoc2)) { s, _, e, _ in countFailure(s, e) }
        check(itemFailures == 3 && manager.safeLocations.isEmpty && delegate.safeLocationCounts.count == safeUpdatesBefore, "perform safe location actions fail")

        var delegatedURL: URL?
        itemFailures = 0
        manager.perform(action: FMIPCreateDelegatedURLShareAction(beaconIdentifier: unknownItem.identifier)) { s, u, e in countFailure(s, e); delegatedURL = u }
        check(itemFailures == 1 && delegatedURL == nil, "perform(FMIPCreateDelegatedURLShareAction) makes no URL")

        let shareItemDone = SendableFlag()
        manager.perform(action: FMIPShareItemAction(item: item1, handles: ["a@example.com"])) { s, _, errors in if s == .failed && errors.count == 1 { shareItemDone.value = true } }
        let acceptDone = SendableFlag()
        manager.perform(action: FMIPAcceptShareAction(shareIdentifier: shareRecvd.identifier)) { s, e in if s == .failed && e != nil { acceptDone.value = true } }
        let stopDone = SendableFlag()
        manager.perform(action: FMIPStopSharingAction(beaconIdentifier: unknownItem.identifier, force: true)) { s, e in if s == .failed && e != nil { stopDone.value = true } }
        let reqDone = SendableFlag()
        manager.perform(action: FMIPRequestShareAction(beaconIdentifier: unknownItem.identifier)) { s, e in if s == .failed && e != nil { reqDone.value = true } }
        let stopDelDone = SendableFlag()
        manager.perform(action: FMIPStopDelegatedURLShareAction(beaconIdentifier: unknownItem.identifier)) { s, e in if s == .failed && e != nil { stopDelDone.value = true } }
        check(shareItemDone.value && acceptDone.value && stopDone.value && reqDone.value && stopDelDone.value && delegate.shareUpdates == shareUpdatesBefore, "perform share actions fail")

        manager.enqueue(actionEvent: FMIPActionEvent(type: .playSound, ownerContext: .owner, productType: .airTag))
        manager.enqueue(notificationLaunchEvent: FMIPNotificationAuthLaunchEvent(findMyNotificationAuthStatus: UNAuthorizationStatusAuthorized, utAlertAuthStatus: UNAuthorizationStatusDenied))
        manager.enqueue(notificationPromptEvent: FMIPNotificationAuthPromptEvent(authEventResponse: .granted))

        print("fmipcore_api: \(passed)/\(passed + failed) checks passed")
        Darwin.exit(failed == 0 ? 0 : 1)
    }
}
