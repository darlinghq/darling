// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import FMIPCoreShims

// Clean-room default configuration constants (GUESS).
public let FMIPCorePreferenceDomain: String = "com.apple.icloud.fmipcore"
public let FMIPNoItemsKBArticleLink: String = "https://support.apple.com/HT210967"
public let FMIPDefaultOwnerIdentifier: String = "owner"
public let FMIPDefaultBeaconOwnerIdentifier: String = "beacon-owner"
public let FMIPOldLocationAgeThresholdInSeconds: Double = 86_400.0

public var FMIPItemsTabEnabled: Bool {
    FMIPGlobalConfig(.itemsTabEnabled, fallback: true)
}

public var FMIPShowLocationSource: Bool {
    FMUserDefaults.shared.bool(for: "FMIPShowLocationSource") ?? false
}

public var FMIPShowCrowdSourcedLocationOnly: Bool {
    FMUserDefaults.shared.bool(for: "FMIPShowCrowdSourcedLocationOnly") ?? false
}

public enum FMIPConfigValue: String, Equatable, Hashable {
    case itemsTabEnabled = "itemsTabEnabled"
    case batteryRecyclingLink = "batteryRecyclingLink"
    case inaccuracyRadiusThreshold = "inaccuracyRadiusThreshold"
}

public func FMIPGlobalConfig<T>(_ configValue: FMIPConfigValue, fallback: T) -> T {
    if let stored = FMUserDefaults.shared.object(for: configValue.rawValue) as? T {
        return stored
    }
    return fallback
}

public enum FMWindowStatePrefKeys: String, Equatable, Hashable {
    case windowVisible = "windowVisible"
    case frontMostWindow = "frontMostWindow"
}

public struct FMUserDefaults {
    public static let shared = FMUserDefaults()

    private let suiteName: String

    public init(suiteName: String = FMIPCorePreferenceDomain) {
        self.suiteName = suiteName
    }

    private var defaults: UserDefaults {
        UserDefaults(suiteName: suiteName) ?? .standard
    }

    public func double(for key: String) -> Double? {
        guard let raw = defaults.object(forKey: key) else { return nil }
        if let number = raw as? NSNumber {
            return number.doubleValue
        }
        return raw as? Double
    }

    internal func bool(for key: String) -> Bool? {
        guard let raw = defaults.object(forKey: key) else { return nil }
        if let number = raw as? NSNumber {
            return number.boolValue
        }
        return raw as? Bool
    }

    internal func object(for key: String) -> Any? {
        defaults.object(forKey: key)
    }
}

open class FMDemoManager {
    public static var devicesDemoEnabled: Bool {
        FMUserDefaults.shared.bool(for: "FMIPDevicesDemoEnabled") ?? false
    }

    public init() {}
}

public struct FMOSActivity {
    public static func start(_ description: StaticString, execute: @convention(block) () -> Void) {
        _ = description
        execute()
    }
}

public extension String {
    static var emailPredicate: NSPredicate {
        NSPredicate(format: "SELF MATCHES %@", "[A-Z0-9a-z._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,64}")
    }

    var isEmail: Bool {
        guard !isEmpty else { return false }
        let parts = split(separator: "@", omittingEmptySubsequences: false)
        guard parts.count == 2 else { return false }
        let local = parts[0]
        let domain = parts[1]
        guard !local.isEmpty, !domain.isEmpty else { return false }

        let localAllowed = CharacterSet(charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._%+-")
        guard local.unicodeScalars.allSatisfy({ $0.isASCII && localAllowed.contains($0) }) else {
            return false
        }

        let labels = domain.split(separator: ".", omittingEmptySubsequences: false)
        guard labels.count >= 2 else { return false }
        let domainAllowed = CharacterSet(charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-")
        for label in labels.dropLast() {
            guard !label.isEmpty,
                  label.unicodeScalars.allSatisfy({ $0.isASCII && domainAllowed.contains($0) }) else {
                return false
            }
        }
        guard let tld = labels.last, tld.count >= 2, tld.count <= 64 else { return false }
        let tldAllowed = CharacterSet(charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")
        return tld.unicodeScalars.allSatisfy({ $0.isASCII && tldAllowed.contains($0) })
    }

    var isPhoneNumber: Bool {
        let trimmed = trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else { return false }
        let body = trimmed.hasPrefix("+") ? Substring(trimmed.dropFirst()) : Substring(trimmed)
        let allowed = CharacterSet(charactersIn: "0123456789()- .")
        guard body.unicodeScalars.allSatisfy({ $0.isASCII && allowed.contains($0) }) else { return false }
        let digitCount = body.unicodeScalars.filter { $0.value >= 48 && $0.value <= 57 }.count
        return digitCount >= 7 && digitCount <= 15
    }

    var characterCount: Int {
        count
    }

    func deletingPrefix(_ prefix: String) -> String {
        guard !prefix.isEmpty, hasPrefix(prefix) else { return self }
        return String(dropFirst(prefix.count))
    }
}

public extension SPUnknownBeacon {
    var productId: Int {
        let selector = Selector(("productId"))
        if responds(to: selector), let number = value(forKey: "productId") as? NSNumber {
            return number.integerValue
        }
        return 0
    }
}
