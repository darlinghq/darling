// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Contacts
import CoreLocation
import FMFCoreShims
import Foundation

public struct FMFSchedule: Equatable {
    public struct DaysOfWeek: OptionSet, Equatable, Hashable, Sendable {
        public let rawValue: Int

        public init(rawValue: Int) {
            self.rawValue = rawValue
        }

        public static var none: DaysOfWeek { DaysOfWeek(rawValue: 0) }
        public static var sunday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 0) }
        public static var monday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 1) }
        public static var tuesday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 2) }
        public static var wednesday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 3) }
        public static var thursday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 4) }
        public static var friday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 5) }
        public static var saturday: DaysOfWeek { DaysOfWeek(rawValue: 1 << 6) }
    }

    public var daysOfWeek: DaysOfWeek
    public var startHour: Int
    public var startMin: Int
    public var endHour: Int
    public var endMin: Int
    public var timeZone: TimeZone?

    public init() {
        self.daysOfWeek = .none
        self.startHour = 0
        self.startMin = 0
        self.endHour = 0
        self.endMin = 0
        self.timeZone = nil
    }
}

public struct FMFAddress: Equatable {
    public let postalAddress: CNPostalAddress
    public let formattedAddress: String
    public let formattedAddressLines: [String]?
    public let displayAddress: String?
    public let displayAddressWithStreetName: String?
    public let displayAddressWithoutStreetName: String?
    public let mapFormattedAddress: String?
    public let poiAddressModern: String?
    public let streetAddressModern: String?
    public let smallAddressModern: String?
    public let mediumAddressModern: String?
    public let largeAddressModern: String?
    public let coarseAddressModern: String?
    public let levelType: FMFAddressLevelType

    private static func stringProperty(_ object: NSObject, selector name: String) -> String? {
        guard object.responds(to: Selector(name)) else { return nil }
        return object.value(forKey: name) as? String
    }

    public init(from placemark: CLPlacemark) {
        let mutable = CNMutablePostalAddress()
        if let thoroughfare = Self.stringProperty(placemark, selector: "thoroughfare"), !thoroughfare.isEmpty {
            if let sub = Self.stringProperty(placemark, selector: "subThoroughfare"), !sub.isEmpty {
                mutable.street = "\(sub) \(thoroughfare)"
            } else {
                mutable.street = thoroughfare
            }
        } else if placemark.responds(to: Selector(("postalAddress"))),
                  let existing = placemark.value(forKey: "postalAddress") as? CNPostalAddress,
                  !existing.street.isEmpty {
            mutable.street = existing.street
        }
        if let locality = Self.stringProperty(placemark, selector: "locality") { mutable.city = locality }
        if let area = Self.stringProperty(placemark, selector: "administrativeArea") { mutable.state = area }
        if let postalCode = Self.stringProperty(placemark, selector: "postalCode") { mutable.postalCode = postalCode }
        if let country = Self.stringProperty(placemark, selector: "country") { mutable.country = country }
        let name = Self.stringProperty(placemark, selector: "name")

        let copied = (mutable.copy() as? CNPostalAddress) ?? CNPostalAddress()
        self.postalAddress = copied
        let lines = Self.formattedAddressLines(for: copied)
        self.formattedAddressLines = lines
        let joined = lines?.joined(separator: ", ") ?? name ?? ""
        self.formattedAddress = joined
        let display = joined.isEmpty ? nil : joined
        self.displayAddress = display
        self.displayAddressWithStreetName = display
        let withoutStreetParts = [mutable.city, mutable.state, mutable.country].filter { !$0.isEmpty }
        let withoutStreet = withoutStreetParts.isEmpty ? nil : withoutStreetParts.joined(separator: ", ")
        self.displayAddressWithoutStreetName = withoutStreet
        self.mapFormattedAddress = display
        self.poiAddressModern = name
        self.streetAddressModern = mutable.street.isEmpty ? nil : mutable.street
        self.smallAddressModern = display
        self.mediumAddressModern = withoutStreet ?? display
        self.largeAddressModern = mutable.state.isEmpty ? (mutable.country.isEmpty ? nil : mutable.country) : mutable.state
        self.coarseAddressModern = mutable.country.isEmpty ? nil : mutable.country

        if !mutable.street.isEmpty {
            self.levelType = .street
        } else if !mutable.city.isEmpty {
            self.levelType = .city
        } else if !mutable.state.isEmpty {
            self.levelType = .state
        } else {
            self.levelType = .country
        }
    }

    public static func formattedAddressLines(for postalAddress: CNPostalAddress) -> [String]? {
        var lines: [String] = []
        if !postalAddress.street.isEmpty { lines.append(postalAddress.street) }
        let cityState = [postalAddress.city, postalAddress.state, postalAddress.postalCode]
            .filter { !$0.isEmpty }
            .joined(separator: " ")
        if !cityState.isEmpty { lines.append(cityState) }
        if !postalAddress.country.isEmpty { lines.append(postalAddress.country) }
        return lines.isEmpty ? nil : lines
    }

    public static func == (lhs: FMFAddress, rhs: FMFAddress) -> Bool {
        lhs.formattedAddress == rhs.formattedAddress
            && lhs.levelType == rhs.levelType
            && lhs.displayAddress == rhs.displayAddress
            && lhs.poiAddressModern == rhs.poiAddressModern
            && lhs.postalAddress == rhs.postalAddress
    }
}

public struct FMFLabel: Equatable, Hashable, Sendable {
    public let value: String
    public let labelSaveType: FMFLabelSaveType?
    public let labelSourceType: FMFLabelSourceType?

    public var localizedValue: String {
        Self.defaultLabelFor(localizedLabel: value)?.localizedLabel ?? value
    }

    public init?(value: String?, labelSaveType: FMFLabelSaveType?, labelSourceType: FMFLabelSourceType?) {
        guard let value, !value.isEmpty else { return nil }
        self.value = value
        self.labelSaveType = labelSaveType
        self.labelSourceType = labelSourceType
    }

    public static func defaultLabels(includingOther: Bool) -> [FMFDefaultLabel] {
        if includingOther {
            return [.home, .work, .school, .gym, .other]
        }
        return [.home, .work, .school, .gym]
    }

    public static func defaultLabelFor(localizedLabel: String) -> FMFDefaultLabel? {
        FMFDefaultLabel.allCases.first {
            $0.localizedLabel.caseInsensitiveCompare(localizedLabel) == .orderedSame
                || $0.rawValue.caseInsensitiveCompare(localizedLabel) == .orderedSame
        }
    }
}

public struct FMFLabelledLocation: Equatable, Hashable, Sendable {
    public let label: FMFLabel?
    public let userId: String?
    public let latitude: Double?
    public let longitude: Double?

    public init(label: FMFLabel?, userId: String?, latitude: Double?, longitude: Double?) {
        self.label = label
        self.userId = userId
        self.latitude = latitude
        self.longitude = longitude
    }
}

public struct FMFLocation: Equatable {
    public let identifier: String?
    public let location: CLLocation?
    public let address: FMFAddress?
    public let label: FMFLabel?
    private let labelledLocations: [FMFLabelledLocation]?
    public let locationSource: FMFLocationSource
    public let isLivePaused: Bool
    public let isLivePending: Bool
    public let isSecureLocation: Bool
    public let locateInProgress: Bool
    public let isOld: Bool
    public let motionActivityState: SPMotionActivityState?

    public var debugDescription: String {
        "FMFLocation(id: \(identifier ?? "nil"), label: \(label?.value ?? "nil"), source: \(locationSource))"
    }

    public init(
        from location: CLLocation,
        address: FMFAddress?,
        label: FMFLabel?,
        labels: [FMFLabelledLocation]?
    ) {
        self.identifier = nil
        self.location = location
        self.address = address
        self.label = label
        self.labelledLocations = labels
        self.locationSource = .legacy
        self.isLivePaused = false
        self.isLivePending = false
        self.isSecureLocation = false
        self.locateInProgress = false
        self.isOld = false
        self.motionActivityState = nil
    }

    public func labels(with sourceType: FMFLabelSourceType) -> [FMFLabel]? {
        guard let labelledLocations else { return nil }
        let matched = labelledLocations.compactMap { entry -> FMFLabel? in
            guard let lbl = entry.label, lbl.labelSourceType == sourceType else { return nil }
            return lbl
        }
        return matched.isEmpty ? nil : matched
    }

    public static func == (lhs: FMFLocation, rhs: FMFLocation) -> Bool {
        lhs.identifier == rhs.identifier
            && lhs.address == rhs.address
            && lhs.label == rhs.label
            && lhs.labelledLocations == rhs.labelledLocations
            && lhs.locationSource == rhs.locationSource
            && lhs.isLivePaused == rhs.isLivePaused
            && lhs.isLivePending == rhs.isLivePending
            && lhs.isSecureLocation == rhs.isSecureLocation
            && lhs.locateInProgress == rhs.locateInProgress
            && lhs.isOld == rhs.isOld
            && lhs.motionActivityState == rhs.motionActivityState
            && lhs.location == rhs.location
    }
}
