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
// GUESS: nothing here can animate, so a controller is stopped and no longer valid from the start: it never reports
// playing, paused or complete.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
open class AnimationPlaybackController {
    var _time: TimeInterval = 0
    let _duration: TimeInterval
    let _speed: Float = 1.0
    let _blendFactor: Float = 1.0

    init(duration: TimeInterval) {
        self._duration = max(0, duration)
    }

    open var isPaused: Bool { false }
    open var isComplete: Bool { false }

    open func pause() {}

    open func resume() {}

    open func stop() {}
}

@available(macOS 12.0, iOS 15.0, *)
extension AnimationPlaybackController {
    public var isValid: Bool { false }
    public var isPlaying: Bool { false }
    public var isStopped: Bool { true }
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
    public internal(set) final var availableAnimations: [AnimationResource] = []
    private var isNinja: Bool = false

    var _position: SIMD3<Float> = .zero
    var _orientation: simd_quatf = simd_quatf(angle: 0, axis: SIMD3<Float>(0, 1, 0)) {
        didSet { _shearedMatrix = nil }
    }
    var _scale: SIMD3<Float> = SIMD3<Float>(repeating: 1) {
        didSet { _shearedMatrix = nil }
    }
    // The local rotation and scale, when keeping the world transform needs a shear that a rotation and a scale cannot
    // express; _orientation and _scale then hold the nearest ones. Setting either of them replaces it.
    private var _shearedMatrix: simd_float3x3?

    open var components: ComponentSet {
        get { ComponentSet(storage: componentStorage) }
        set { componentStorage.components = newValue.storage.components }
    }

    // GUESS: there is no RealityKit core behind an entity. The core reference only identifies the Entity object; no core
    // function accepts it.
    open var __coreEntity: __EntityRef {
        __EntityRef(rawValue: Unmanaged.passUnretained(self).toOpaque())
    }

    public init() {}

    private static func _linear(_ rotation: simd_quatf, _ scale: SIMD3<Float>) -> simd_float3x3 {
        simd_float3x3(columns: (rotation.act(SIMD3<Float>(scale.x, 0, 0)),
                                rotation.act(SIMD3<Float>(0, scale.y, 0)),
                                rotation.act(SIMD3<Float>(0, 0, scale.z))))
    }

    private var _localLinear: simd_float3x3 {
        _shearedMatrix ?? Entity._linear(_orientation, _scale)
    }

    // The transform of this entity in the space of the root of its hierarchy.
    private var _worldTransform: (linear: simd_float3x3, position: SIMD3<Float>) {
        guard let parent else { return (_localLinear, _position) }
        let base = parent._worldTransform
        return (base.linear * _localLinear, base.position + base.linear * _position)
    }

    // Splits a local matrix into rotation and scale, and keeps the matrix when those two do not give it back.
    // GUESS: the values that position, orientation and scale report for a sheared entity are those of RealityKit's
    // decomposition; here the x axis keeps its direction and the others are made orthogonal to it.
    private func _setLocalLinear(_ matrix: simd_float3x3) {
        let (a, b, c) = matrix.columns
        var scale = SIMD3<Float>(simd_length(a), simd_length(b), simd_length(c))
        if matrix.determinant < 0 { scale.x = -scale.x }
        let x = a / scale.x
        let y = simd_normalize(b - x * simd_dot(x, b))
        let z = simd_cross(x, y)
        let rotation = simd_quatf(simd_float3x3(columns: (x, y, z)))
        _orientation = rotation
        _scale = scale
        let (ra, rb, rc) = Entity._linear(rotation, scale).columns
        let error = max(simd_length(ra - a), simd_length(rb - b), simd_length(rc - c))
        if error > 1e-5 * max(abs(scale.x), abs(scale.y), abs(scale.z)) {
            _shearedMatrix = matrix
        }
    }

    func _addChildImpl(_ entity: Entity, preservingWorldTransform: Bool) {
        guard entity !== self else { return }
        var ancestor = self.parent
        while let current = ancestor {
            if current === entity { return }
            ancestor = current.parent
        }
        let world = entity._worldTransform
        if let oldParent = entity.parent, oldParent !== self {
            oldParent.children.removeAll { $0 === entity }
        }
        if !children.contains(where: { $0 === entity }) {
            children.append(entity)
        }
        entity.parent = self
        if preservingWorldTransform {
            let base = _worldTransform
            // A zero scale cannot be undone; the local transform is then left as it was.
            if base.linear.determinant != 0 {
                let inverse = base.linear.inverse
                entity._position = inverse * (world.position - base.position)
                let linear = inverse * world.linear
                if linear.determinant != 0 {
                    entity._setLocalLinear(linear)
                }
            }
        }
    }

    // GUESS: visual bounds are always empty and animations play nothing.
    // Visual bounds are the extent of the geometry of an entity and its descendants. No component here carries
    // geometry, so the box is empty, as that of an entity without a model.
    func _visualBoundsImpl(
        recursive: Bool,
        relativeTo referenceEntity: Entity?,
        excludeInactive: Bool
    ) -> BoundingBox {
        return BoundingBox()
    }

    // GUESS: the controller is returned, but nothing moves and no completion event follows.
    public final func playAnimation(
        _ resource: AnimationResource,
        transitionDuration: TimeInterval = 0,
        startsPaused: Bool = false
    ) -> AnimationPlaybackController {
        return AnimationPlaybackController(duration: resource.duration)
    }

    // GUESS: marks the entity as an internal/ninja scene entity.
    public final func turnIntoNinja() {
        isNinja = true
    }
}

@available(macOS 12.0, iOS 15.0, *)
extension Entity {
    // GUESS: USDZ and Reality files cannot be decoded here, so loading always throws: CocoaError.fileNoSuchFile for
    // anything that is not an existing local file, CocoaError.featureUnsupported for one that is.
    public convenience init(contentsOf url: URL, withName name: String? = nil) async throws {
        var isDirectory: ObjCBool = false
        guard url.isFileURL,
              FileManager.default.fileExists(atPath: url.path, isDirectory: &isDirectory),
              !isDirectory.boolValue else {
            throw CocoaError(.fileNoSuchFile)
        }
        self.init()
        throw CocoaError(.featureUnsupported)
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
    public internal(set) final var __anchoringType: __REAnchoringType? = nil

    open var anchors: AnchorCollection {
        AnchorCollection(storage: anchorStorage)
    }

    open var __interactionService: __RKEntityInteractionService {
        interactionServiceStorage
    }

    public init(name: String = "") {
        self.name = name
    }

    // GUESS: there are no core scenes to wrap; every call returns a new, empty Scene.
    public static func fromCore(_ handle: OpaquePointer) -> Scene {
        _ = handle
        return Scene()
    }

    open func addAnchor(_ anchor: HasAnchoring) {
        anchors.append(anchor)
    }

    // GUESS: nothing publishes scene events here, so the handler is never called.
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
