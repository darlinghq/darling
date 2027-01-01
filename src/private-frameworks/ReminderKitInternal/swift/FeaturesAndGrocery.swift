// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import ReminderKit

public enum REMFeatureFlags: String, CaseIterable {
    case urgentAlert
    case autoCategorize
    case reportAConcern
    case viewAnnotation
    case axSupport_macOS
    case timeZoneSupport

    public var isEnabled: Bool {
        let key = "REMFeatureFlag.\(rawValue)"
        if let override = UserDefaults.standard.object(forKey: key) as? Bool {
            return override
        }
        switch self {
        case .urgentAlert, .autoCategorize, .viewAnnotation, .axSupport_macOS, .timeZoneSupport:
            return true
        case .reportAConcern:
            return false
        }
    }
}

public enum REMTimeOfDay: Int, CaseIterable, Equatable, Hashable {
    case morning
    case afternoon
    case evening
    case night

    public var localizedTimeRangeString: String {
        switch self {
        case .morning:
            return "9:00 AM - 12:00 PM"
        case .afternoon:
            return "12:00 PM - 5:00 PM"
        case .evening:
            return "5:00 PM - 9:00 PM"
        case .night:
            return "9:00 PM - 12:00 AM"
        }
    }
}

open class REMGroceryLanguage: Equatable {
    public static let None = REMGroceryLanguage(uiLocale: nil, displayName: "None")

    public let uiLocale: String?
    open var displayName: String

    public init(uiLocale: String?, displayName: String) {
        self.uiLocale = uiLocale
        self.displayName = displayName
    }

    public static func allLanguages() -> [REMGroceryLanguage] {
        [
            REMGroceryLanguage(uiLocale: "en_US", displayName: "English (US)"),
            REMGroceryLanguage(uiLocale: "en_GB", displayName: "English (UK)"),
            REMGroceryLanguage(uiLocale: "fr_FR", displayName: "French"),
            REMGroceryLanguage(uiLocale: "de_DE", displayName: "German"),
            REMGroceryLanguage(uiLocale: "es_ES", displayName: "Spanish"),
            REMGroceryLanguage(uiLocale: "it_IT", displayName: "Italian"),
            REMGroceryLanguage(uiLocale: "ja_JP", displayName: "Japanese"),
            REMGroceryLanguage(uiLocale: "zh_CN", displayName: "Chinese (Simplified)"),
        ]
    }

    public static func groceryLanguage(fromModelBaseLocaleID localeID: String?) -> REMGroceryLanguage {
        guard let raw = localeID?.trimmingCharacters(in: .whitespacesAndNewlines), !raw.isEmpty else {
            return .None
        }
        let normalized = raw.replacingOccurrences(of: "-", with: "_")
        if let exact = allLanguages().first(where: { $0.uiLocale?.caseInsensitiveCompare(normalized) == .orderedSame }) {
            return exact
        }
        let languagePrefix = normalized.split(separator: "_").first.map(String.init)?.lowercased() ?? ""
        if let match = allLanguages().first(where: {
            $0.uiLocale?.split(separator: "_").first?.lowercased() == languagePrefix
        }) {
            return match
        }
        return .None
    }

    public static func == (lhs: REMGroceryLanguage, rhs: REMGroceryLanguage) -> Bool {
        lhs.uiLocale == rhs.uiLocale && lhs.displayName == rhs.displayName
    }
}

public final class REMGroceryDummyModel {
    private static let supportedBaseLocales: [String: String] = [
        "en": "en_US",
        "fr": "fr_FR",
        "de": "de_DE",
        "es": "es_ES",
        "it": "it_IT",
        "ja": "ja_JP",
        "zh": "zh_CN",
    ]

    public static func isSupported(localeIdentifier: String) throws -> Bool {
        try modelBaseLocale(for: localeIdentifier) != nil
    }

    public static func modelBaseLocale(for localeIdentifier: String) throws -> String? {
        let trimmed = localeIdentifier.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else { return nil }
        let normalized = trimmed.replacingOccurrences(of: "-", with: "_")
        guard let lang = normalized.split(separator: "_").first?.lowercased() else {
            return nil
        }
        return supportedBaseLocales[lang]
    }
}

public final class REMGroceryDataView {
    public static func fetchSecondaryGroceryLocale(
        store: REMStore,
        modelBaseLocaleConversion: Bool
    ) throws -> REMSecondaryGroceryLocale {
        _ = store
        _ = modelBaseLocaleConversion
        return REMSecondaryGroceryLocale()
    }
}

public enum REMGenerativeModelsFeature: Equatable, Hashable {
    case intelligentReminderExtraction
    case autoCategorization
}

public enum REMGenerativeModelsAvailabilityRestrictedReason: Equatable, Hashable {
    case unsupportedHardware
    case unsupportedLocale
    case regionRestricted
    case disabled
}

public protocol REMGenerativeModelsAvailabilityManagerType {
}

extension REMGenerativeModelsAvailabilityManagerType {
    public func supportsFeature(_ feature: REMGenerativeModelsFeature) -> Bool {
        availabilityRestrictedReason(feature) == nil
    }

    public func availabilityRestrictedReason(
        _ feature: REMGenerativeModelsFeature
    ) -> REMGenerativeModelsAvailabilityRestrictedReason? {
        _ = feature
        return .unsupportedHardware
    }
}

public final class REMGenerativeModelsAvailabilityManager: REMGenerativeModelsAvailabilityManagerType {
    public static let shared = REMGenerativeModelsAvailabilityManager()

    private init() {
    }

    public func isMainlandChina(feature: REMGenerativeModelsFeature) -> Bool {
        _ = feature
        return Locale.current.regionCode?.uppercased() == "CN"
    }
}
