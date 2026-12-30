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

/// A component that can be attached to an `Entity`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol Component {}

/// Base protocol for events published by a `Scene` or `EventService`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol Event {}

/// An object that can emit events.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol EventSource: AnyObject {}

/// Namespace for scene lifecycle and update events.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public enum SceneEvents {
    public struct Update: Event {
        public let scene: Scene
        public let deltaTime: TimeInterval

        public init(scene: Scene, deltaTime: TimeInterval) {
            self.scene = scene
            self.deltaTime = deltaTime
        }
    }
}

/// Event emitted around engine render frames.
// GUESS: fields and availability of EngineRenderEvent (undocumented SPI).
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public struct EngineRenderEvent: Event, Sendable {
    public let deltaTime: TimeInterval

    public init(deltaTime: TimeInterval = 0) {
        self.deltaTime = deltaTime
    }
}

/// Service managing typed event subscriptions.
// GUESS: nothing publishes events here, so a subscription's handler is never called.
@available(macOS 12.0, iOS 15.0, *)
public protocol EventService: AnyObject {}

@available(macOS 12.0, iOS 15.0, *)
protocol _EventRegistry {
    func _registerSubscription(
        eventType: Any.Type,
        source: EventSource?,
        componentType: Component.Type?,
        handler: @escaping (Any) -> Void
    ) -> Cancellable
}

@available(macOS 12.0, iOS 15.0, *)
extension EventService {
    public func subscribe<E: Sendable>(
        to event: E.Type,
        on sourceObject: EventSource?,
        componentType: Component.Type?,
        _ handler: @escaping (E) -> Void
    ) -> Cancellable {
        // An EventService of the application's own has nowhere to register.
        guard let registry = self as? _EventRegistry else { return AnyCancellable {} }
        return registry._registerSubscription(
            eventType: event,
            source: sourceObject,
            componentType: componentType
        ) { payload in
            if let typed = payload as? E {
                handler(typed)
            }
        }
    }
}

/// Image-based lighting environment resource.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public final class EnvironmentResource {
    private static let sharedDefault = EnvironmentResource()

    public init() {}

    // GUESS: defaultObject() returns a shared placeholder environment resource.
    public static func defaultObject() -> EnvironmentResource {
        sharedDefault
    }
}

/// Component providing image-based lighting for an entity hierarchy.
@available(macOS 12.0, iOS 15.0, *)
public struct ImageBasedLightComponent: Component {
    public enum Source {
        case single(EnvironmentResource)
    }

    public var source: Source
    public var intensityExponent: Float
    public var isGlobal: Bool

    public init(source: Source, intensityExponent: Float = 0.0) {
        self.source = source
        self.intensityExponent = intensityExponent
        self.isGlobal = false
    }

    // GUESS: global flag controls whether the light applies scene-wide.
    public init(source: Source, intensityExponent: Float = 0.0, global: Bool) {
        self.source = source
        self.intensityExponent = intensityExponent
        self.isGlobal = global
    }
}

/// Component storing perspective camera projection parameters.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public struct PerspectiveCameraComponent: Component, Equatable {
    public var fieldOfViewInDegrees: Float
    public var near: Float
    public var far: Float

    public init(near: Float = 0.01, far: Float = .infinity, fieldOfViewInDegrees: Float = 60.0) {
        self.near = near
        self.far = far
        self.fieldOfViewInDegrees = fieldOfViewInDegrees
    }
}

/// Protocol for entities participating in a parent/child hierarchy.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol HasHierarchy: Entity {}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
extension HasHierarchy {
    public func addChild(_ entity: Entity, preservingWorldTransform: Bool = false) {
        _addChildImpl(entity, preservingWorldTransform: preservingWorldTransform)
    }
}

/// Protocol for entities that carry a 3D transform and visual bounds.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol HasTransform: Entity {}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
extension HasTransform {
    public var position: SIMD3<Float> {
        get { _position }
        set { _position = newValue }
    }

    public var orientation: simd_quatf {
        get { _orientation }
        set { _orientation = newValue }
    }

    public var scale: SIMD3<Float> {
        get { _scale }
        set { _scale = newValue }
    }

    public func visualBounds(
        recursive: Bool = true,
        relativeTo referenceEntity: Entity? = nil,
        excludeInactive: Bool = false
    ) -> BoundingBox {
        _visualBoundsImpl(
            recursive: recursive,
            relativeTo: referenceEntity,
            excludeInactive: excludeInactive
        )
    }
}

/// Protocol for entities that can be anchored to a `Scene`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol HasAnchoring: Entity {}

/// Protocol for entities that provide a `PerspectiveCameraComponent`.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
public protocol HasPerspectiveCamera: Entity {}

@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
extension HasPerspectiveCamera {
    public var camera: PerspectiveCameraComponent {
        get { components[PerspectiveCameraComponent.self] ?? PerspectiveCameraComponent() }
        set { components[PerspectiveCameraComponent.self] = newValue }
    }
}
