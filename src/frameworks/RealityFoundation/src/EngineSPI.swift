//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

import Combine
import Foundation
import Metal

// Internal engine, service-locator, anchoring, and interaction SPI types.
// These double-underscored symbols are undocumented RealityFoundation SPI; their names,
// shapes, and minimal runtime behavior are derived from symbol demand analysis.
// GUESS: availability, opaque handle lifetimes, and service backing implementations.
// GUESS: there is no RealityKit engine or core here. The core handles (__coreRenderManager, __handle, coreServiceLocator)
// are private zeroed blocks which only identify their owner; no core function accepts them.

final class _EventHub: @unchecked Sendable {
    private struct Entry {
        let id: UUID
        let eventType: ObjectIdentifier
        weak var source: EventSource?
        let hasSourceFilter: Bool
        let handler: (Any) -> Void
    }

    private let lock = NSLock()
    private var entries: [Entry] = []

    func subscribe(
        eventType: Any.Type,
        source: EventSource?,
        componentType: Component.Type?,
        handler: @escaping (Any) -> Void
    ) -> Cancellable {
        _ = componentType
        let id = UUID()
        let entry = Entry(
            id: id,
            eventType: ObjectIdentifier(eventType),
            source: source,
            hasSourceFilter: source != nil,
            handler: handler
        )
        lock.lock()
        entries.append(entry)
        lock.unlock()
        return AnyCancellable { [weak self] in
            guard let self else { return }
            self.lock.lock()
            self.entries.removeAll { $0.id == id }
            self.lock.unlock()
        }
    }
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public struct __EntityRef {
    private let rawValue: Any

    init(rawValue: Any) {
        self.rawValue = rawValue
    }

    public func __as<T>(_ type: T.Type) -> T {
        if let typed = rawValue as? T {
            return typed
        }
        if let ptr = rawValue as? UnsafeMutableRawPointer {
            if T.self == OpaquePointer.self {
                return OpaquePointer(ptr) as! T
            }
            if T.self == UnsafeRawPointer.self {
                return UnsafeRawPointer(ptr) as! T
            }
            let bits = UInt(bitPattern: ptr)
            if T.self == UInt64.self {
                return UInt64(bits) as! T
            }
            if T.self == UInt.self {
                return bits as! T
            }
            if T.self == Int.self {
                return Int(bitPattern: bits) as! T
            }
        }
        fatalError("__EntityRef.__as(\(type)) cannot cast \(Swift.type(of: rawValue))")
    }
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public enum __REAnchoringType {
    public struct Alignment: Equatable, Sendable {
        public let rawValue: UInt64

        public init(rawValue: UInt64 = 0) {
            self.rawValue = rawValue
        }

        public static var vertical: Alignment { Alignment(rawValue: 2) }
    }

    public struct Classification: Equatable, Sendable {
        public let rawValue: UInt64

        public init(rawValue: UInt64 = 0) {
            self.rawValue = rawValue
        }
    }

    case surface(Alignment, Classification)
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public struct __EngineServiceMaskRef {
    private let rawValue: Any

    public init(_ rawValue: Any = UInt64(0)) {
        self.rawValue = rawValue
    }

    public static func __fromCore(_ value: Any) -> __EngineServiceMaskRef {
        __EngineServiceMaskRef(value)
    }

    public func __as<T>(_ type: T.Type) -> T {
        if let typed = rawValue as? T {
            return typed
        }
        let bits: UInt64?
        switch rawValue {
        case let v as UInt64: bits = v
        case let v as Int: bits = UInt64(bitPattern: Int64(v))
        case let v as UInt: bits = UInt64(v)
        case let v as UInt32: bits = UInt64(v)
        case let v as Int32: bits = UInt64(bitPattern: Int64(v))
        default: bits = nil
        }
        if let bits {
            if T.self == UInt64.self { return bits as! T }
            if T.self == Int.self { return Int(truncatingIfNeeded: bits) as! T }
            if T.self == UInt.self { return UInt(truncatingIfNeeded: bits) as! T }
            if T.self == UInt32.self { return UInt32(truncatingIfNeeded: bits) as! T }
            if T.self == Int32.self { return Int32(truncatingIfNeeded: bits) as! T }
        }
        fatalError("__EngineServiceMaskRef.__as(\(type)) cannot cast \(Swift.type(of: rawValue))")
    }
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class __Engine {
    public struct Configuration {
        public var __createServices: __EngineServiceMaskRef
        public var __updateServices: __EngineServiceMaskRef

        public init() {
            self.__createServices = __EngineServiceMaskRef(UInt64(0))
            self.__updateServices = __EngineServiceMaskRef(UInt64(0))
        }
    }

    let configuration: Configuration

    init(configuration: Configuration = Configuration()) {
        self.configuration = configuration
    }

    // GUESS: there is no engine to run, so it does not start and never reports running.
    open var isRunning: Bool { false }

    open func __start() {}

    open func __stop() {}
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol __SceneService: AnyObject {
    func append(scene: Scene)
    func remove(scene: Scene)
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol __RenderService: AnyObject {
    var device: MTLDevice { get }
    var __coreRenderManager: OpaquePointer { get }
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol __REAssetService: AnyObject {
    var __handle: OpaquePointer { get }
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol __RKEntityInteractionService: AnyObject {}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class __RKEntityInteractionManager {
    open var areInteractionsEnabled: Bool = true
    open var automaticallyInvokesStartTrigger: Bool = true

    public init() {}

    open func __removeAllInteractions() {}
}

final class _DefaultInteractionService: __RKEntityInteractionService {}

final class _DefaultSceneService: __SceneService {
    private let lock = NSLock()
    private var scenes: [Scene] = []

    func append(scene: Scene) {
        lock.lock()
        if !scenes.contains(where: { $0 === scene }) {
            scenes.append(scene)
        }
        lock.unlock()
    }

    func remove(scene: Scene) {
        lock.lock()
        scenes.removeAll { $0 === scene }
        lock.unlock()
    }
}

final class _DefaultRenderService: __RenderService {
    private let lock = NSLock()
    private var cachedDevice: MTLDevice?
    private let managerStorage = UnsafeMutablePointer<UInt8>.allocate(capacity: 1)

    init() {
        managerStorage.initialize(to: 0)
    }

    deinit {
        managerStorage.deallocate()
    }

    var device: MTLDevice {
        lock.lock()
        defer { lock.unlock() }
        if let existing = cachedDevice {
            return existing
        }
        if let dev = MTLCreateSystemDefaultDevice() {
            cachedDevice = dev
            return dev
        }
        fatalError("RealityFoundation.__RenderService.device: no Metal device available")
    }

    var __coreRenderManager: OpaquePointer {
        OpaquePointer(managerStorage)
    }
}

final class _DefaultAssetService: __REAssetService {
    private let handleStorage = UnsafeMutablePointer<UInt8>.allocate(capacity: 1)

    init() {
        handleStorage.initialize(to: 0)
    }

    deinit {
        handleStorage.deallocate()
    }

    var __handle: OpaquePointer {
        OpaquePointer(handleStorage)
    }
}

@available(macOS 12.0, iOS 15.0, *)
final class _DefaultEventService: EventService, _EventRegistry {
    private let hub = _EventHub()

    func _registerSubscription(
        eventType: Any.Type,
        source: EventSource?,
        componentType: Component.Type?,
        handler: @escaping (Any) -> Void
    ) -> Cancellable {
        hub.subscribe(eventType: eventType, source: source, componentType: componentType, handler: handler)
    }
}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class __ServiceLocator {
    private static let lock = NSLock()
    private static var _shared: __ServiceLocator?

    private let locatorStorage = UnsafeMutablePointer<UInt8>.allocate(capacity: 1)
    private let _engine: __Engine
    private let _sceneService: __SceneService = _DefaultSceneService()
    private let _renderService: __RenderService = _DefaultRenderService()
    private let _assetService: __REAssetService = _DefaultAssetService()
    private let _eventServiceStorage: AnyObject?

    init(configuration: __Engine.Configuration = __Engine.Configuration()) {
        self.locatorStorage.initialize(to: 0)
        self._engine = __Engine(configuration: configuration)
        if #available(macOS 12.0, iOS 15.0, *) {
            self._eventServiceStorage = _DefaultEventService()
        } else {
            self._eventServiceStorage = nil
        }
    }

    deinit {
        locatorStorage.deallocate()
    }

    public static var shared: __ServiceLocator {
        lock.lock()
        defer { lock.unlock() }
        if let existing = _shared {
            return existing
        }
        let created = __ServiceLocator()
        _shared = created
        return created
    }

    public static func __createSharedIfNeeded(with configuration: __Engine.Configuration) {
        lock.lock()
        defer { lock.unlock() }
        if _shared == nil {
            _shared = __ServiceLocator(configuration: configuration)
        }
    }

    open var engine: __Engine { _engine }
    open var sceneService: __SceneService { _sceneService }
    open var renderService: __RenderService { _renderService }
    open var assetService: __REAssetService { _assetService }

    @available(macOS 12.0, iOS 15.0, *)
    open var eventService: EventService {
        _eventServiceStorage as! EventService
    }

    open var coreServiceLocator: OpaquePointer {
        OpaquePointer(locatorStorage)
    }
}
