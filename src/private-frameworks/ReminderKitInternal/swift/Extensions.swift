// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Accounts
import CoreLocation
import Foundation
import ObjectiveC
import ReminderKit

extension CharacterSet {
    public static var hashtagTokenPrefixCharacters: CharacterSet {
        CharacterSet(charactersIn: "#\u{FF03}")
    }

    public static var hashtagTokenAllowedCharacters: CharacterSet {
        var allowed = CharacterSet.alphanumerics
        allowed.insert(charactersIn: "_-")
        return allowed
    }
}

extension URL {
    public var domain: String? {
        guard let rawHost = host?.trimmingCharacters(in: .whitespacesAndNewlines),
              !rawHost.isEmpty else {
            return nil
        }
        let lower = rawHost.lowercased()
        if lower.hasPrefix("www.") && lower.dropFirst(4).contains(".") {
            return String(lower.dropFirst(4))
        }
        return lower
    }
}

extension Date {
    public static var referenceDate: Date {
        Date(timeIntervalSinceReferenceDate: 0)
    }

    public var startOfDay: Date {
        Calendar.current.startOfDay(for: self)
    }

    public var endOfDay: Date {
        let calendar = Calendar.current
        let start = calendar.startOfDay(for: self)
        if let nextDay = calendar.date(byAdding: .day, value: 1, to: start) {
            return nextDay.addingTimeInterval(-1)
        }
        return start.addingTimeInterval(86399)
    }
}

extension String {
    public static var hashtagTokenDefaultPrefix: String {
        "#"
    }

    public func addingHashtagPrefix() -> String {
        if let first = unicodeScalars.first,
           CharacterSet.hashtagTokenPrefixCharacters.contains(first) {
            return self
        }
        return Self.hashtagTokenDefaultPrefix + self
    }
}

extension StringProtocol {
    public func foldedStringForWriting(locale: Locale? = nil) -> String {
        String(self).folding(
            options: [.caseInsensitive, .diacriticInsensitive, .widthInsensitive],
            locale: locale
        )
    }

    public func trimmingUnicodeScalars(in set: CharacterSet) -> String {
        let str = String(self)
        let scalars = str.unicodeScalars
        var start = scalars.startIndex
        var end = scalars.endIndex
        while start < end && set.contains(scalars[start]) {
            start = scalars.index(after: start)
        }
        while end > start {
            let prev = scalars.index(before: end)
            if set.contains(scalars[prev]) {
                end = prev
            } else {
                break
            }
        }
        return String(scalars[start..<end])
    }
}

extension Bool {
    public var yesno: String {
        self ? "YES" : "NO"
    }
}

extension Optional {
    public var descriptionOrNil: String {
        switch self {
        case .some(let value):
            return String(describing: value)
        case .none:
            return "<nil>"
        }
    }

    public func tryUnwrap(
        _ message: String = "",
        file: String = #file,
        line: Int = #line
    ) throws -> Wrapped {
        if let value = self {
            return value
        }
        let detail = message.isEmpty
            ? "Unexpected nil optional at \(file):\(line)"
            : "\(message) (\(file):\(line))"
        throw NSError(
            domain: "com.apple.reminderkitinternal.unwrap",
            code: 1,
            userInfo: [NSLocalizedDescriptionKey: detail]
        )
    }
}

extension Collection {
    public var single: Element? {
        var iterator = makeIterator()
        guard let first = iterator.next(), iterator.next() == nil else {
            return nil
        }
        return first
    }
}

extension Dictionary {
    public func removingNils<T>() -> [Key: T] where Value == T? {
        var result: [Key: T] = [:]
        result.reserveCapacity(count)
        for (key, value) in self {
            if let unwrapped = value {
                result[key] = unwrapped
            }
        }
        return result
    }

    public mutating func merge(takingValuesIn other: [Key: Value]) {
        merge(other) { _, new in new }
    }

    public func merging(takingValuesIn other: [Key: Value]) -> [Key: Value] {
        merging(other) { _, new in new }
    }
}

extension Sequence {
    public func removingNils<T>() -> [T] where Element == T? {
        compactMap { $0 }
    }

    public func compactMapToSet<T: Hashable>(_ transform: (Element) throws -> T?) rethrows -> Set<T> {
        var result: Set<T> = []
        for element in self {
            if let mapped = try transform(element) {
                result.insert(mapped)
            }
        }
        return result
    }

    public func completeCompactMap<T>(_ transform: (Element) throws -> T?) rethrows -> [T]? {
        var result: [T] = []
        for element in self {
            guard let mapped = try transform(element) else {
                return nil
            }
            result.append(mapped)
        }
        return result
    }

    public func unique<T: Hashable>(by keyForValue: (Element) throws -> T) rethrows -> [Element] {
        var seen: Set<T> = []
        var result: [Element] = []
        for element in self {
            let key = try keyForValue(element)
            if seen.insert(key).inserted {
                result.append(element)
            }
        }
        return result
    }

    public func firstMap<T>(_ transform: (Element) throws -> T?) rethrows -> T? {
        for element in self {
            if let mapped = try transform(element) {
                return mapped
            }
        }
        return nil
    }

    public func mapToSet<T: Hashable>(_ transform: (Element) throws -> T) rethrows -> Set<T> {
        var result: Set<T> = []
        for element in self {
            result.insert(try transform(element))
        }
        return result
    }
}

extension Sequence where Element: Hashable {
    public func filterToSet(_ isIncluded: (Element) throws -> Bool) rethrows -> Set<Element> {
        var result: Set<Element> = []
        for element in self where try isIncluded(element) {
            result.insert(element)
        }
        return result
    }

    public func unique() -> [Element] {
        var seen: Set<Element> = []
        var result: [Element] = []
        for element in self where seen.insert(element).inserted {
            result.append(element)
        }
        return result
    }
}

extension Error {
    public func isREMError(withErrorCode code: REMErrorCode) -> Bool {
        let nsError = self as NSError
        return nsError.domain == REMErrorDomain && nsError.code == code.rawValue
    }

    public var rem_errorDescription: String {
        let nsError = self as NSError
        return "\(nsError.domain) (\(nsError.code)): \(nsError.localizedDescription)"
    }
}

private func _rkiRegionGeometry(_ region: CLCircularRegion) -> (CLLocationCoordinate2D, Double)? {
    let cls: AnyClass = type(of: region)
    let centerSel = NSSelectorFromString("center")
    let radiusSel = NSSelectorFromString("radius")
    guard let centerMethod = class_getInstanceMethod(cls, centerSel),
          let radiusMethod = class_getInstanceMethod(cls, radiusSel),
          let centerEnc = method_getTypeEncoding(centerMethod),
          let radiusEnc = method_getTypeEncoding(radiusMethod),
          String(cString: centerEnc).hasPrefix("{"),
          String(cString: radiusEnc).hasPrefix("d") else {
        return nil
    }
    typealias CenterIMP = @convention(c) (AnyObject, Selector) -> CLLocationCoordinate2D
    typealias RadiusIMP = @convention(c) (AnyObject, Selector) -> Double
    let getCenter = unsafeBitCast(method_getImplementation(centerMethod), to: CenterIMP.self)
    let getRadius = unsafeBitCast(method_getImplementation(radiusMethod), to: RadiusIMP.self)
    let center = getCenter(region, centerSel)
    let radius = getRadius(region, radiusSel)
    guard CLLocationCoordinate2DIsValid(center), radius.isFinite else {
        return nil
    }
    return (center, max(0, radius))
}

private func _rkiHaversineDistance(_ a: CLLocationCoordinate2D, _ b: CLLocationCoordinate2D) -> Double {
    let earthRadius = 6_371_000.0
    let lat1 = a.latitude * .pi / 180.0
    let lat2 = b.latitude * .pi / 180.0
    let dLat = (b.latitude - a.latitude) * .pi / 180.0
    let dLon = (b.longitude - a.longitude) * .pi / 180.0
    let sinLat = sin(dLat / 2.0)
    let sinLon = sin(dLon / 2.0)
    let h = sinLat * sinLat + cos(lat1) * cos(lat2) * sinLon * sinLon
    let clamped = min(1.0, max(0.0, h))
    return 2.0 * earthRadius * asin(sqrt(clamped))
}

extension CLCircularRegion {
    public func overlaps(_ other: CLCircularRegion) -> Bool {
        if self === other {
            return true
        }
        guard let (c1, r1) = _rkiRegionGeometry(self),
              let (c2, r2) = _rkiRegionGeometry(other) else {
            return isEqual(other)
        }
        return _rkiHaversineDistance(c1, c2) <= (r1 + r2)
    }
}

extension ACAccount {
    public var rem_loggableDescription: String {
        "<\(type(of: self)): \(Unmanaged.passUnretained(self).toOpaque())>"
    }

    public var rem_childCalDAVAccountEnabledForReminders: ACAccount? {
        nil
    }
}

extension ACAccountStore {
    public struct MigrationSet {
        public let calDAV: ACAccount
        public let eligibleForAutoCloudKitMigration: Bool

        public init(calDAV: ACAccount, eligibleForAutoCloudKitMigration: Bool) {
            self.calDAV = calDAV
            self.eligibleForAutoCloudKitMigration = eligibleForAutoCloudKitMigration
        }
    }

    public func rem_migrationSets() -> [MigrationSet] {
        []
    }
}

extension REMLocalizedTimeOfDay {
    public var creationHour: Int {
        switch rawValue {
        case REMLocalizedTimeOfDayMorning.rawValue:
            return 9
        case REMLocalizedTimeOfDayAfternoon.rawValue:
            return 12
        case REMLocalizedTimeOfDayEvening.rawValue:
            return 18
        case REMLocalizedTimeOfDayNight.rawValue:
            return 21
        default:
            return 9
        }
    }
}
