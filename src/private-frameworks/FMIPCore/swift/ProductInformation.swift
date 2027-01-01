// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public protocol FMIPAnyProductInformation {
    var manufacturerName: String { get }
    var modelName: String { get }
    var productIdentifier: Int { get }
    var appBundleIdentifier: String? { get }
}

public struct FMIPB389ProductInformation: FMIPAnyProductInformation, Equatable, Hashable {
    public let manufacturerName: String
    public let modelName: String
    public let vendorIdentifier: Int
    public let productIdentifier: Int
    public let appBundleIdentifier: String?

    public init(
        manufacturerName: String = "Apple Inc.",
        modelName: String = "AirTag",
        vendorIdentifier: Int = 0x004C,
        productIdentifier: Int = 1,
        appBundleIdentifier: String? = nil
    ) {
        self.manufacturerName = manufacturerName
        self.modelName = modelName
        self.vendorIdentifier = vendorIdentifier
        self.productIdentifier = productIdentifier
        self.appBundleIdentifier = appBundleIdentifier
    }
}

public struct FMIPZeusProductInformation: FMIPAnyProductInformation, Equatable, Hashable {
    public let manufacturerName: String
    public let modelName: String
    public let vendorIdentifier: Int
    public let productIdentifier: Int
    public let appBundleIdentifier: String?

    public init(
        manufacturerName: String = "Apple Inc.",
        modelName: String = "Accessory",
        vendorIdentifier: Int = 0x004C,
        productIdentifier: Int = 0,
        appBundleIdentifier: String? = nil
    ) {
        self.manufacturerName = manufacturerName
        self.modelName = modelName
        self.vendorIdentifier = vendorIdentifier
        self.productIdentifier = productIdentifier
        self.appBundleIdentifier = appBundleIdentifier
    }
}

public struct FMIPHawkeyeProductInformation: FMIPAnyProductInformation, Equatable, Hashable {
    public enum AssetType: Equatable, Hashable {
        case hero
        case list

        public static func == (lhs: AssetType, rhs: AssetType) -> Bool {
            switch (lhs, rhs) {
            case (.hero, .hero), (.list, .list):
                return true
            default:
                return false
            }
        }
    }

    public enum AssetScale: Equatable, Hashable {
        case x1
        case x2
        case x3
    }

    public let identifier: String
    public let manufacturerName: String
    public let modelName: String
    public let productIdentifier: Int
    public let appBundleIdentifier: String?
    public let requiresAudioSafetyAlert: Bool
    public let requiresAdditionalConnectionTime: Bool
    private let assetBaseURL: URL

    public init(
        identifier: String,
        manufacturerName: String = "",
        modelName: String = "",
        productIdentifier: Int = 0,
        appBundleIdentifier: String? = nil,
        requiresAudioSafetyAlert: Bool = false,
        requiresAdditionalConnectionTime: Bool = false,
        assetBaseURL: URL = URL(string: "https://statici.icloud.com/fmipcore/assets") ?? URL(fileURLWithPath: "/fmipcore/assets")
    ) {
        self.identifier = identifier
        self.manufacturerName = manufacturerName
        self.modelName = modelName
        self.productIdentifier = productIdentifier
        self.appBundleIdentifier = appBundleIdentifier
        self.requiresAudioSafetyAlert = requiresAudioSafetyAlert
        self.requiresAdditionalConnectionTime = requiresAdditionalConnectionTime
        self.assetBaseURL = assetBaseURL
    }

    public func assetURL(for assetType: AssetType, scale: AssetScale) -> URL {
        let typeSegment: String = (assetType == .hero) ? "hero" : "list"
        let scaleSegment: String
        switch scale {
        case .x1: scaleSegment = "1x"
        case .x2: scaleSegment = "2x"
        case .x3: scaleSegment = "3x"
        }
        return assetBaseURL
            .appendingPathComponent(identifier)
            .appendingPathComponent("\(typeSegment)@\(scaleSegment).png")
    }
}

public enum FMIPProductType: Equatable, Hashable {
    case b389(info: FMIPB389ProductInformation?)
    case zeus(info: FMIPZeusProductInformation)
    case hawkeye(info: FMIPHawkeyeProductInformation?)
    case unknown

    public var isAirTag: Bool {
        if case .b389 = self { return true }
        return false
    }

    public var isZeus: Bool {
        if case .zeus = self { return true }
        return false
    }

    public var isAccessory: Bool {
        switch self {
        case .b389, .zeus, .hawkeye:
            return true
        case .unknown:
            return false
        }
    }

    public var productInformation: FMIPAnyProductInformation? {
        switch self {
        case .b389(let info): return info
        case .zeus(let info): return info
        case .hawkeye(let info): return info
        case .unknown: return nil
        }
    }

    public static func == (lhs: FMIPProductType, rhs: FMIPProductType) -> Bool {
        switch (lhs, rhs) {
        case (.b389(let l), .b389(let r)): return l == r
        case (.zeus(let l), .zeus(let r)): return l == r
        case (.hawkeye(let l), .hawkeye(let r)): return l == r
        case (.unknown, .unknown): return true
        default: return false
        }
    }
}

public struct FMIPItemRole: Equatable, Hashable {
    public let emoji: String

    public init(emoji: String = "") {
        self.emoji = emoji
    }
}

public struct FMIPDiscoveredAccessory: Equatable, Hashable {
    public let identifier: UUID
    public let name: String

    public init(identifier: UUID = UUID(), name: String = "") {
        self.identifier = identifier
        self.name = name
    }
}
