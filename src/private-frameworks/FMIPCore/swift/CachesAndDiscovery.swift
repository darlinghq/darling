// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import CoreGraphics

private enum FMImageCacheError: Error {
    case notFound
}

open class FMImageCache<Request, Delegate, Image> {
    private let converter: (Data) -> Image?
    private let lock = NSLock()
    private var storage: [AnyHashable: Image] = [:]

    required public init(converter: @escaping (Data) -> Image?) {
        self.converter = converter
    }

    private func cacheKey(for request: Request) -> AnyHashable {
        if let hashable = request as? AnyHashable {
            return hashable
        }
        return AnyHashable(String(describing: request))
    }

    public func store(data: Data, for request: Request) -> Image? {
        guard let image = converter(data) else { return nil }
        let key = cacheKey(for: request)
        lock.lock()
        storage[key] = image
        lock.unlock()
        return image
    }

    public func store(image: Image, for request: Request) {
        let key = cacheKey(for: request)
        lock.lock()
        storage[key] = image
        lock.unlock()
    }

    open func cachedImage(for request: Request, completion: ((Result<Image, Error>) -> Void)? = nil) -> Image? {
        let key = cacheKey(for: request)
        lock.lock()
        let hit = storage[key]
        lock.unlock()

        if let hit {
            let result: Result<Image, Error> = .success(hit)
            completion?(result)
            forwardToDelegate(request: request, result: result)
            return hit
        }

        let miss: Result<Image, Error> = .failure(FMImageCacheError.notFound)
        completion?(miss)
        forwardToDelegate(request: request, result: miss)
        return nil
    }

    open func forwardToDelegate(request: Request, result: Result<Image, Error>) {
        _ = (request, result)
    }

    open func purge() {
        lock.lock()
        storage.removeAll()
        lock.unlock()
    }

    open func preload(requests: [Request]) {
        var seen: Set<AnyHashable> = []
        for request in requests {
            let key = cacheKey(for: request)
            if seen.insert(key).inserted {
                _ = cachedImage(for: request, completion: nil)
            }
        }
    }
}

public struct FMIPDeviceImageCacheRequest: Equatable, Hashable, CustomDebugStringConvertible {
    public let `class`: String
    public let model: String
    public let color: String?
    public let size: FMIPDeviceImageSize
    public let variant: FMIPDeviceImageVariant
    public let scale: CGFloat

    public init(
        `class`: String,
        model: String,
        color: String?,
        size: FMIPDeviceImageSize,
        variant: FMIPDeviceImageVariant,
        scale: CGFloat
    ) {
        self.`class` = `class`
        self.model = model
        self.color = color
        self.size = size
        self.variant = variant
        self.scale = scale
    }

    public init(device: FMIPDevice, size: FMIPDeviceImageSize, scale: CGFloat) {
        self.`class` = device.category
        self.model = device.rawModel
        self.color = device.color
        self.size = size
        self.variant = (device.status == .online) ? .online : .offline
        self.scale = scale
    }

    public init(itemParts: Set<FMIPItem>, device: FMIPDevice, size: FMIPDeviceImageSize, scale: CGFloat) {
        let primary = FMIPItemGroup.primaryPart(group: itemParts)
        self.`class` = device.category.isEmpty ? (primary?.name ?? "") : device.category
        self.model = device.rawModel.isEmpty ? (primary?.serialNumber ?? "") : device.rawModel
        self.color = device.color
        self.size = size
        self.variant = (device.status == .online) ? .online : .offline
        self.scale = scale
    }

    public static func allRequests(for device: FMIPDevice, scale: CGFloat) -> [FMIPDeviceImageCacheRequest] {
        [
            FMIPDeviceImageCacheRequest(device: device, size: .list, scale: scale),
            FMIPDeviceImageCacheRequest(device: device, size: .infobox, scale: scale),
        ]
    }

    public var debugDescription: String {
        "FMIPDeviceImageCacheRequest(class: \(`class`), model: \(model), color: \(color ?? "nil"), size: \(size), variant: \(variant), scale: \(scale))"
    }
}

open class FMIPDeviceImageCache<Image>: FMImageCache<FMIPDeviceImageCacheRequest, AnyObject, Image> {
    required public init(converter: @escaping (Data) -> Image?) {
        super.init(converter: converter)
    }

    deinit {}
}

public struct FMIPItemImageCacheRequest: Equatable, Hashable {
    public let emoji: String
    public let size: FMIPItemImageSize
    public let scale: CGFloat
    public let backgroundColor: CGColor
    public let osVersion: String

    public init(
        emoji: String,
        size: FMIPItemImageSize,
        scale: CGFloat,
        backgroundColor: CGColor,
        osVersion: String
    ) {
        self.emoji = emoji
        self.size = size
        self.scale = scale
        self.backgroundColor = backgroundColor
        self.osVersion = osVersion
    }

    public static func == (lhs: FMIPItemImageCacheRequest, rhs: FMIPItemImageCacheRequest) -> Bool {
        lhs.emoji == rhs.emoji &&
        lhs.size == rhs.size &&
        lhs.scale == rhs.scale &&
        lhs.osVersion == rhs.osVersion &&
        CFEqual(lhs.backgroundColor, rhs.backgroundColor)
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(emoji)
        hasher.combine(size)
        hasher.combine(scale)
        hasher.combine(osVersion)
        hasher.combine(CFHash(backgroundColor))
    }
}

open class FMIPItemImageCache<Image>: FMImageCache<FMIPItemImageCacheRequest, AnyObject, Image> {
    required public init(converter: @escaping (Data) -> Image?) {
        super.init(converter: converter)
    }

    deinit {}
}

open class FMIPReverseGeocodingCache {
    public let preferredLocale: Locale?
    private let lock = NSLock()
    private var cachedAddresses: [String: FMIPAddress] = [:]

    public init(preferredLocale: Locale?) {
        self.preferredLocale = preferredLocale
    }

    public func cacheAddress(_ address: FMIPAddress, forIdentifier identifier: String) {
        lock.lock()
        cachedAddresses[identifier] = address
        lock.unlock()
    }

    open func address(for safeLocation: FMIPSafeLocation, completion: @escaping (FMIPAddress?) -> Void) {
        if let existing = safeLocation.address {
            cacheAddress(existing, forIdentifier: safeLocation.identifier)
            completion(existing)
            return
        }
        lock.lock()
        let cached = cachedAddresses[safeLocation.identifier]
        lock.unlock()
        completion(cached)
    }

    open func address(for separationLocation: FMIPSeparationLocation, completion: @escaping (FMIPAddress?) -> Void) {
        completion(separationLocation.address)
    }
}

public protocol FMIPAccessoryDiscoveryControllerCallbacks {}

public protocol FMIPAccessoryDiscoveryControllerProtocol: AnyObject {}

open class FMIPUnknownAccessoryDiscoveryController: FMIPAccessoryDiscoveryControllerProtocol {
    public struct Callbacks: FMIPAccessoryDiscoveryControllerCallbacks {
        public var discoveredAccessoriesCallback: ((Set<FMIPUnknownItem>) -> Void)?
        public var lostAccessoriesCallback: ((Set<FMIPUnknownItem>) -> Void)?
        public var accessoryDiscoveryFinished: ((Set<FMIPUnknownItem>) -> Void)?
        public var errorHandler: ((FMIPAccessoryError) -> Void)?

        public init() {}
    }

    private let lock = NSLock()
    private var _discoveredAccessories: Set<FMIPUnknownItem> = []
    private var isDiscovering: Bool = false
    private var _callbacks: Callbacks = Callbacks()

    open var callbacks: Callbacks {
        get {
            lock.lock(); defer { lock.unlock() }
            return _callbacks
        }
        set {
            lock.lock()
            _callbacks = newValue
            lock.unlock()
        }
    }

    public init() {}

    open var discoveredAccessories: Set<FMIPUnknownItem> {
        lock.lock()
        let snapshot = _discoveredAccessories
        lock.unlock()
        return snapshot
    }

    public func updateDiscoveredAccessories(_ accessories: Set<FMIPUnknownItem>) {
        lock.lock()
        let previous = _discoveredAccessories
        _discoveredAccessories = accessories
        let currentCallbacks = _callbacks
        lock.unlock()

        let added = accessories.subtracting(previous)
        let removed = previous.subtracting(accessories)
        if !added.isEmpty {
            currentCallbacks.discoveredAccessoriesCallback?(added)
        }
        if !removed.isEmpty {
            currentCallbacks.lostAccessoriesCallback?(removed)
        }
    }

    open func startDiscovery(completion: ((Result<Void, FMIPAccessoryError>) -> Void)?) {
        lock.lock()
        isDiscovering = true
        lock.unlock()
        completion?(.success(()))
    }

    open func stopDiscovery(completion: ((Result<Void, FMIPAccessoryError>) -> Void)?) {
        lock.lock()
        let wasDiscovering = isDiscovering
        isDiscovering = false
        let snapshot = _discoveredAccessories
        let currentCallbacks = _callbacks
        lock.unlock()
        if wasDiscovering {
            currentCallbacks.accessoryDiscoveryFinished?(snapshot)
        }
        completion?(.success(()))
    }

    open func accessory(with identifier: UUID) -> FMIPUnknownItem? {
        lock.lock()
        let match = _discoveredAccessories.first(where: { $0.identifier == identifier })
        lock.unlock()
        return match
    }
}
