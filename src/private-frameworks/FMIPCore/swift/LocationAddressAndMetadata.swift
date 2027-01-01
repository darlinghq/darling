// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import CoreLocation

public struct FMIPAddress: Equatable, Hashable {
    public let label: String?
    public let streetName: String?
    public let streetAddress: String?
    public let displayAddress: String?
    public let formattedAddressLines: [String]?
    public let mapItemFormattedAddress: String?
    public let poiAddressModern: String?
    public let streetAddressModern: String?
    public let smallAddressModern: String?
    public let mediumAddressModern: String?
    public let largeAddressModern: String?
    public let coarseAddressModern: String?

    public init(
        label: String? = nil,
        streetName: String? = nil,
        streetAddress: String? = nil,
        displayAddress: String? = nil,
        formattedAddressLines: [String]? = nil,
        mapItemFormattedAddress: String? = nil,
        poiAddressModern: String? = nil,
        streetAddressModern: String? = nil,
        smallAddressModern: String? = nil,
        mediumAddressModern: String? = nil,
        largeAddressModern: String? = nil,
        coarseAddressModern: String? = nil
    ) {
        self.label = label
        self.streetName = streetName
        self.streetAddress = streetAddress
        self.displayAddress = displayAddress
        self.formattedAddressLines = formattedAddressLines
        self.mapItemFormattedAddress = mapItemFormattedAddress
        self.poiAddressModern = poiAddressModern
        self.streetAddressModern = streetAddressModern
        self.smallAddressModern = smallAddressModern
        self.mediumAddressModern = mediumAddressModern
        self.largeAddressModern = largeAddressModern
        self.coarseAddressModern = coarseAddressModern
    }

    internal static func from(placemark: CLPlacemark, label: String? = nil) -> FMIPAddress? {
        func stringProp(_ key: String) -> String? {
            guard placemark.responds(to: Selector((key))),
                  let value = placemark.value(forKey: key) as? String,
                  !value.isEmpty else {
                return nil
            }
            return value
        }
        let name = stringProp("name")
        let thoroughfare = stringProp("thoroughfare")
        let subThoroughfare = stringProp("subThoroughfare")
        let locality = stringProp("locality")
        let administrativeArea = stringProp("administrativeArea")
        let country = stringProp("country")

        let streetParts = [subThoroughfare, thoroughfare].compactMap { $0 }
        let street = streetParts.isEmpty ? nil : streetParts.joined(separator: " ")
        let cityParts = [locality, administrativeArea, country].compactMap { $0 }
        let cityLine = cityParts.isEmpty ? nil : cityParts.joined(separator: ", ")
        let lines = [street, cityLine].compactMap { $0 }
        let display = lines.isEmpty ? name : lines.joined(separator: ", ")

        if display == nil && thoroughfare == nil && locality == nil && administrativeArea == nil && country == nil {
            return nil
        }
        return FMIPAddress(
            label: label,
            streetName: thoroughfare,
            streetAddress: street,
            displayAddress: display,
            formattedAddressLines: lines.isEmpty ? nil : lines,
            mapItemFormattedAddress: display,
            poiAddressModern: name,
            streetAddressModern: street,
            smallAddressModern: street ?? locality,
            mediumAddressModern: cityLine ?? display,
            largeAddressModern: display,
            coarseAddressModern: locality ?? administrativeArea ?? country
        )
    }
}

public struct FMIPLocation: Equatable, CustomDebugStringConvertible {
    public let location: CLLocation
    public let locationType: FMIPLocationType

    public init(location: CLLocation, type: FMIPLocationType) {
        self.location = location
        self.locationType = type
    }

    public var isOld: Bool {
        let sel = Selector(("timestamp"))
        if location.responds(to: sel), let ts = location.value(forKey: "timestamp") as? Date {
            return -ts.timeIntervalSinceNow > FMIPOldLocationAgeThresholdInSeconds
        }
        return false
    }

    public var debugDescription: String {
        "FMIPLocation(type: \(locationType), isOld: \(isOld))"
    }

    public static func == (lhs: FMIPLocation, rhs: FMIPLocation) -> Bool {
        lhs.locationType == rhs.locationType && lhs.location.isEqual(rhs.location)
    }
}

public struct FMIPHistoricalLocation: Equatable {
    public let location: CLLocation

    public init(location: CLLocation) {
        self.location = location
    }

    public static func == (lhs: FMIPHistoricalLocation, rhs: FMIPHistoricalLocation) -> Bool {
        lhs.location.isEqual(rhs.location)
    }
}

public struct FMIPPerson: Equatable, Hashable {
    public let identifier: String
    public let username: String
    public let firstName: String
    public let phoneNumber: String?

    public init(identifier: String, username: String, firstName: String, phoneNumber: String? = nil) {
        self.identifier = identifier
        self.username = username
        self.firstName = firstName
        self.phoneNumber = phoneNumber
    }
}

public struct FMIPPartInfo: Equatable, Hashable {
    public let name: String
    public let type: FMIPPartType
    public let symbol: String?

    public init(name: String, type: FMIPPartType, symbol: String? = nil) {
        self.name = name
        self.type = type
        self.symbol = symbol
    }
}

public struct FMIPAudioChannel: Equatable, Hashable {
    public let name: String
    public let isPlaying: Bool

    public init(name: String, isPlaying: Bool) {
        self.name = name
        self.isPlaying = isPlaying
    }
}

public struct FMIPDeviceLostModeMetadata: Equatable {
    public let status: FMIPActionStatus
    public let timestamp: Date
    public let ownerNumber: String
    public let email: String
    public let message: String
    public let canStopLostMode: Bool
    public let isEmailUpdatesEnabled: Bool

    public init(
        status: FMIPActionStatus = .unknown,
        timestamp: Date = Date(),
        ownerNumber: String = "",
        email: String = "",
        message: String = "",
        canStopLostMode: Bool = true,
        isEmailUpdatesEnabled: Bool = false
    ) {
        self.status = status
        self.timestamp = timestamp
        self.ownerNumber = ownerNumber
        self.email = email
        self.message = message
        self.canStopLostMode = canStopLostMode
        self.isEmailUpdatesEnabled = isEmailUpdatesEnabled
    }
}

public struct FMIPItemLostModeMetadata: Equatable, Hashable {
    public let timestamp: Date
    public let ownerNumber: String
    public let email: String
    public let message: String

    public init(timestamp: Date = Date(), ownerNumber: String = "", email: String = "", message: String = "") {
        self.timestamp = timestamp
        self.ownerNumber = ownerNumber
        self.email = email
        self.message = message
    }
}

public struct FMIPLockMetadata: Equatable {
    public let status: FMIPActionStatus
    public let timestamp: Date

    public init(status: FMIPActionStatus = .unknown, timestamp: Date = Date()) {
        self.status = status
        self.timestamp = timestamp
    }
}

public struct FMIPEraseMetadata: Equatable {
    public let status: FMIPActionStatus
    public let timestamp: Date

    public init(status: FMIPActionStatus = .unknown, timestamp: Date = Date()) {
        self.status = status
        self.timestamp = timestamp
    }
}

public struct FMIPPlaySoundMetadata: Equatable {
    public let status: FMIPActionStatus
    public let timestamp: Date
    public let alertTitle: String?
    public let alertText: String?
    public let cancelButtonTitle: String?
    public let continueButtonTitle: String?

    public init(
        status: FMIPActionStatus = .unknown,
        timestamp: Date = Date(),
        alertTitle: String? = nil,
        alertText: String? = nil,
        cancelButtonTitle: String? = nil,
        continueButtonTitle: String? = nil
    ) {
        self.status = status
        self.timestamp = timestamp
        self.alertTitle = alertTitle
        self.alertText = alertText
        self.cancelButtonTitle = cancelButtonTitle
        self.continueButtonTitle = continueButtonTitle
    }
}

public struct FMIPSafeLocation: Equatable {
    public let identifier: String
    public let name: String?
    public let type: FMIPSafeLocationType
    public let approvalState: FMIPSafeLocationApprovalState
    public let location: FMIPLocation
    public var address: FMIPAddress?

    public init(identifier: String, label: String?, location: CLLocation, placemark: CLPlacemark) {
        self.identifier = identifier
        self.name = label
        let normalized = label?.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        self.type = (normalized == "home") ? .home : .custom
        self.approvalState = .accepted
        self.location = FMIPLocation(location: location, type: .separationLocation)
        self.address = FMIPAddress.from(placemark: placemark, label: label)
    }

    public init(
        identifier: String,
        name: String? = nil,
        type: FMIPSafeLocationType = .custom,
        approvalState: FMIPSafeLocationApprovalState = .accepted,
        location: FMIPLocation,
        address: FMIPAddress? = nil
    ) {
        self.identifier = identifier
        self.name = name
        self.type = type
        self.approvalState = approvalState
        self.location = location
        self.address = address
    }
}

public struct FMIPSeparationLocation: Equatable {
    public let location: FMIPLocation
    public let address: FMIPAddress?
    public let timestamp: Date?

    public init(location: FMIPLocation, address: FMIPAddress?, timestamp: Date?) {
        self.location = location
        self.address = address
        self.timestamp = timestamp
    }

    public func with(address: FMIPAddress?) -> FMIPSeparationLocation {
        FMIPSeparationLocation(location: location, address: address, timestamp: timestamp)
    }
}

public struct FMIPRangingParameters: Equatable, Hashable {
    public let inBTRangeDistanceInMeters: Double

    public init() {
        self.inBTRangeDistanceInMeters = 15.0
    }

    public init(inBTRangeDistanceInMeters: Double) {
        self.inBTRangeDistanceInMeters = inBTRangeDistanceInMeters
    }
}

public struct FMIPBeaconSharingLimits: Equatable, Hashable {
    public let maxCircleMembers: UInt
    public let maxDelegatedShares: UInt

    public static let `default` = FMIPBeaconSharingLimits(maxCircleMembers: 5, maxDelegatedShares: 1)

    public init(maxCircleMembers: UInt, maxDelegatedShares: UInt) {
        self.maxCircleMembers = maxCircleMembers
        self.maxDelegatedShares = maxDelegatedShares
    }
}
