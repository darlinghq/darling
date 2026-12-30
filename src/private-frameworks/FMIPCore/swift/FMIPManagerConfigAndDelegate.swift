// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import FMIPCoreShims

public protocol FMIPAuthenticationUIProvider: AnyObject {
    func authenticationUIProvider(for controller: AKAppleIDAuthenticationController) -> AKAuthenticationUIProvider?
}

public struct FMIPManagerSubsystem: OptionSet, Hashable {
    public let rawValue: Int

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }

    public static let devices = FMIPManagerSubsystem(rawValue: 1 << 0)
    public static let items = FMIPManagerSubsystem(rawValue: 1 << 1)
    public static let unknownItems = FMIPManagerSubsystem(rawValue: 1 << 2)
    public static let safeLocations = FMIPManagerSubsystem(rawValue: 1 << 3)
    public static let all: FMIPManagerSubsystem = [.devices, .items, .unknownItems, .safeLocations]
}

open class FMIPSnapshotHandlers {
    public init() {}
}

open class FMIPManagerConfiguration {
    public let enabledSubsystems: FMIPManagerSubsystem
    public let preferredLocale: Locale
    public weak var authenticationUIProvider: FMIPAuthenticationUIProvider?
    public let snapshotHandlers: FMIPSnapshotHandlers?

    public static var `default`: FMIPManagerConfiguration {
        FMIPManagerConfiguration(
            enabledSubsystems: .all,
            preferredLocale: .current,
            authenticationUIProvider: nil,
            snapshotHandlers: nil
        )
    }

    public init(
        enabledSubsystems: FMIPManagerSubsystem,
        preferredLocale: Locale,
        authenticationUIProvider: FMIPAuthenticationUIProvider?,
        snapshotHandlers: FMIPSnapshotHandlers?
    ) {
        self.enabledSubsystems = enabledSubsystems
        self.preferredLocale = preferredLocale
        self.authenticationUIProvider = authenticationUIProvider
        self.snapshotHandlers = snapshotHandlers
    }
}

public protocol FMIPManagerDelegate: AnyObject {
    func fmipManagerDidInitialize(_ manager: FMIPManager)
    func fmipManagerDidLoadCache(_ manager: FMIPManager)
    func fmipManagerRequestLastLocation(_ manager: FMIPManager)
    func fmipManagerDidRefresh(_ manager: FMIPManager, startDate: Date, endDate: Date, tapContext: [[AnyHashable: Any]])
    func fmipManager(_ manager: FMIPManager, initializationDidFail error: Error?)
    func fmipManager(_ manager: FMIPManager, didReceive alert: FMIPAlert)
    func fmipManager(_ manager: FMIPManager, ownerDidChange owner: FMIPPerson)
    func fmipManager(_ manager: FMIPManager, familyMembersDidChange members: [FMIPPerson])
    func fmipManager(_ manager: FMIPManager, devicesDidChange devices: [FMIPDevice])
    func fmipManager(_ manager: FMIPManager, deviceDidChange device: FMIPDevice)
    func fmipManager(_ manager: FMIPManager, deviceRemoved device: FMIPDevice)
    func fmipManager(_ manager: FMIPManager, itemsDidChange items: [FMIPItem])
    func fmipManager(_ manager: FMIPManager, itemDidChange item: FMIPItem)
    func fmipManager(_ manager: FMIPManager, itemRemoved item: FMIPItem)
    func fmipManager(_ manager: FMIPManager, itemGroupsDidChange itemGroups: [FMIPItemGroup])
    func fmipManager(_ manager: FMIPManager, unknownItemsDidChange unknownItems: [FMIPUnknownItem])
    func fmipManager(_ manager: FMIPManager, safeLocationsDidChange safeLocations: [FMIPSafeLocation])
    func fmipManager(_ manager: FMIPManager, sharesDidChange shares: [FMIPBeaconShare])
    func fmipManager(_ manager: FMIPManager, sharingLimitsDidUpdate limits: FMIPBeaconSharingLimits)
    func fmipManager(_ manager: FMIPManager, rangingParametersDidUpdate parameters: FMIPRangingParameters)
    func fmipManager(_ manager: FMIPManager, separationMonitoringStateDidChange state: FMIPSeparationMonitoringState)
    func fmipManager(_ manager: FMIPManager, utAlertStateDidChange state: FMIPUTAlertState)
    func fmipManager(_ manager: FMIPManager, serverConfigurationChanged configValue: FMIPConfigValue)
    func fmipManager(_ manager: FMIPManager, imageVersionChanged version: String)
}

public extension FMIPManagerDelegate {
    func fmipManagerDidLoadCache(_ manager: FMIPManager) {
        _ = manager
    }
}
