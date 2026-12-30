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
import simd

/// Errors thrown by RealityFoundation asset loading.
@available(macOS 12.0, iOS 15.0, *)
public enum RealityFoundationError: Error, LocalizedError {
    case fileNotFound(URL)
    case unsupportedAsset(URL)

    public var errorDescription: String? {
        switch self {
        case .fileNotFound(let url):
            return "Reality asset not found at \(url.path)"
        case .unsupportedAsset(let url):
            return "Unsupported Reality asset format at \(url.path)"
        }
    }
}

/// A named animation clip that can be played on an `Entity`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public final class AnimationResource {
    public let name: String?
    let duration: TimeInterval

    public init(name: String? = nil, duration: TimeInterval = 0) {
        self.name = name
        self.duration = max(0, duration)
    }

    public func `repeat`(duration: TimeInterval = .infinity) -> AnimationResource {
        AnimationResource(name: name, duration: max(0, duration))
    }
}

/// Controls playback of an `AnimationResource` on an `Entity`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class AnimationPlaybackController {
    private enum State {
        case playing
        case paused
        case stopped
    }

    private var state: State
    var _time: TimeInterval = 0
    let _duration: TimeInterval
    let _speed: Float = 1.0
    let _blendFactor: Float = 1.0

    init(duration: TimeInterval, startsPaused: Bool) {
        self._duration = max(0, duration)
        self.state = startsPaused ? .paused : .playing
    }

    open var isPaused: Bool { state == .paused }
    open var isComplete: Bool { state == .stopped || (_duration > 0 && _time >= _duration) }

    open func pause() {
        if state == .playing {
            state = .paused
        }
    }

    open func resume() {
        if state == .paused {
            state = .playing
        }
    }

    open func stop() {
        state = .stopped
    }

    var _isPlaying: Bool { state == .playing }
    var _isStopped: Bool { state == .stopped }
}

@available(macOS 12.0, iOS 15.0, *)
extension AnimationPlaybackController {
    public var isValid: Bool { true }
    public var isPlaying: Bool { _isPlaying }
    public var isStopped: Bool { _isStopped }
    public var duration: TimeInterval { _duration }
    public var speed: Float { _speed }
    public var blendFactor: Float { _blendFactor }

    public var time: TimeInterval {
        get { _time }
        set { _time = max(0, newValue) }
    }
}

/// A node in a RealityKit scene graph with hierarchy, transform, and typed components.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class Entity: HasHierarchy, HasTransform, EventSource {
    final class ComponentStorage {
        var components: [ObjectIdentifier: any Component] = [:]
    }

    public struct ComponentSet {
        let storage: ComponentStorage

        init(storage: ComponentStorage) {
            self.storage = storage
        }

        public subscript<T: Component>(componentType: T.Type) -> T? {
            get { storage.components[ObjectIdentifier(componentType)] as? T }
            nonmutating set {
                if let value = newValue {
                    storage.components[ObjectIdentifier(componentType)] = value
                } else {
                    storage.components.removeValue(forKey: ObjectIdentifier(componentType))
                }
            }
        }
    }

    private let componentStorage = ComponentStorage()
    open var name: String = ""
    open var isEnabled: Bool = true
    public private(set) weak var parent: Entity?
    public private(set) var children: [Entity] = []
    public final var availableAnimations: [AnimationResource] = []
    private var isNinja: Bool = false

    var _position: SIMD3<Float> = .zero
    var _orientation: simd_quatf = simd_quatf(angle: 0, axis: SIMD3<Float>(0, 1, 0))
    var _scale: SIMD3<Float> = SIMD3<Float>(repeating: 1)

    open var components: ComponentSet {
        get { ComponentSet(storage: componentStorage) }
        set { componentStorage.components = newValue.storage.components }
    }

    // GUESS: __coreEntity wraps an unmanaged pointer to this Entity instance.
    open var __coreEntity: __EntityRef {
        __EntityRef(rawValue: Unmanaged.passUnretained(self).toOpaque())
    }

    public init() {}

    func _addChildImpl(_ entity: Entity, preservingWorldTransform: Bool) {
        guard entity !== self else { return }
        var ancestor = self.parent
        while let current = ancestor {
            if current === entity { return }
            ancestor = current.parent
        }
        if let oldParent = entity.parent, oldParent !== self {
            oldParent.children.removeAll { $0 === entity }
        }
        if !children.contains(where: { $0 === entity }) {
            children.append(entity)
        }
        entity.parent = self
        _ = preservingWorldTransform
    }

    func _visualBoundsImpl(
        recursive: Bool,
        relativeTo referenceEntity: Entity?,
        excludeInactive: Bool
    ) -> BoundingBox {
        if excludeInactive && !isEnabled {
            return BoundingBox()
        }
        var box = BoundingBox(min: _position, max: _position)
        if recursive {
            for child in children {
                let childBox = child._visualBoundsImpl(
                    recursive: true,
                    relativeTo: nil,
                    excludeInactive: excludeInactive
                )
                box = box.union(childBox)
            }
        }
        if let ref = referenceEntity, !box.isEmpty {
            let offset = ref._position
            box = BoundingBox(min: box.min - offset, max: box.max - offset)
        }
        return box
    }

    public final func playAnimation(
        _ resource: AnimationResource,
        transitionDuration: TimeInterval = 0,
        startsPaused: Bool = false
    ) -> AnimationPlaybackController {
        _ = transitionDuration
        return AnimationPlaybackController(duration: resource.duration, startsPaused: startsPaused)
    }

    // GUESS: marks the entity as an internal/ninja scene entity.
    public final func turnIntoNinja() {
        isNinja = true
    }
}

@available(macOS 12.0, iOS 15.0, *)
extension Entity {
    // GUESS: validates that the file URL exists and is not a directory; RealityFoundation does not yet decode USDZ/reality files.
    public convenience init(contentsOf url: URL, withName name: String? = nil) async throws {
        var isDirectory: ObjCBool = false
        guard url.isFileURL,
              FileManager.default.fileExists(atPath: url.path, isDirectory: &isDirectory),
              !isDirectory.boolValue else {
            throw RealityFoundationError.fileNotFound(url)
        }
        self.init()
        self.name = name ?? url.deletingPathExtension().lastPathComponent
    }
}

/// An entity that anchors content to a position in world space.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class AnchorEntity: Entity, HasAnchoring {
    public override init() {
        super.init()
    }

    public convenience init(world position: SIMD3<Float>) {
        self.init()
        self._position = position
    }
}

/// A camera entity with a `PerspectiveCameraComponent`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class PerspectiveCamera: Entity, HasPerspectiveCamera {
    public override init() {
        super.init()
        self.components[PerspectiveCameraComponent.self] = PerspectiveCameraComponent()
    }
}

/// A RealityKit scene holding anchored entity hierarchies and event subscriptions.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class Scene: EventSource {
    final class AnchorStorage {
        var entities: [Entity] = []
    }

    public struct AnchorCollection {
        private let storage: AnchorStorage

        init(storage: AnchorStorage) {
            self.storage = storage
        }

        public var count: Int { storage.entities.count }

        public func append(_ anchor: HasAnchoring) {
            if !storage.entities.contains(where: { $0 === anchor }) {
                storage.entities.append(anchor)
            }
        }

        // GUESS: appends an internal/ninja entity to the scene anchor list.
        public func appendNinja(_ entity: Entity) {
            if !storage.entities.contains(where: { $0 === entity }) {
                storage.entities.append(entity)
            }
        }
    }

    private let anchorStorage = AnchorStorage()
    private let interactionServiceStorage: __RKEntityInteractionService = _DefaultInteractionService()
    private let eventHub = _EventHub()
    open var name: String = ""

    // GUESS: anchoring type metadata defaults to nil unless configured.
    public final var __anchoringType: __REAnchoringType? = nil

    open var anchors: AnchorCollection {
        AnchorCollection(storage: anchorStorage)
    }

    open var __interactionService: __RKEntityInteractionService {
        interactionServiceStorage
    }

    public init(name: String = "") {
        self.name = name
    }

    // GUESS: wraps a raw core scene handle into a Scene instance.
    public static func fromCore(_ handle: OpaquePointer) -> Scene {
        _ = handle
        return Scene()
    }

    open func addAnchor(_ anchor: HasAnchoring) {
        anchors.append(anchor)
    }

    public final func subscribe<E: Event>(
        to event: E.Type,
        on sourceObject: EventSource?,
        _ handler: @escaping (E) -> Void
    ) -> Cancellable {
        eventHub.subscribe(eventType: event, source: sourceObject, componentType: nil) { payload in
            if let typed = payload as? E {
                handler(typed)
            }
        }
    }
}
