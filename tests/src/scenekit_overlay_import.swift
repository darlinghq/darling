// Copyright (C) 2026 Darling developers
//
// Typecheck of what the Swift SceneKit overlay (darling-swift overlays/SceneKit) needs from the SceneKit Clang
// module: the SCNBoundingVolume methods, the refined factories and the Swift names.
// Build: swiftc -typecheck scenekit_overlay_import.swift -target x86_64-apple-macosx26.0 -sdk <SDK>

import Foundation
import SceneKit

func volume(_ object: SCNBoundingVolume) -> (SCNVector3, SCNVector3, CGFloat) {
    var minimum = SCNVector3Zero, maximum = SCNVector3Zero, center = SCNVector3Zero
    var radius: CGFloat = 0
    _ = object.__getBoundingBoxMin(&minimum, max: &maximum)
    _ = object.__getBoundingSphereCenter(&center, radius: &radius)
    object.__setBoundingBoxMin(&minimum, max: &maximum)
    return (minimum, maximum, radius)
}

func adopters(_ node: SCNNode, _ geometry: SCNGeometry) -> [SCNBoundingVolume] {
    return [node, geometry]
}

func sources(_ vectors: [SCNVector3], _ points: [CGPoint], _ data: Data) -> Bool {
    _ = SCNGeometrySource(__vertices: vectors, count: vectors.count)
    _ = SCNGeometrySource(__normals: vectors, count: vectors.count)
    _ = SCNGeometrySource(__textureCoordinates: points, count: points.count)
    let source = SCNGeometrySource(data: data, semantic: SCNGeometrySourceSemanticVertex, vectorCount: 1,
                                   usesFloatComponents: true, componentsPerVector: 3, bytesPerComponent: 4,
                                   dataOffset: 0, dataStride: 12)
    _ = SCNGeometryElement(data: data, primitiveType: .triangles, primitiveCount: 1, bytesPerIndex: 2)
    return source!.usesFloatComponents
}

func entry(_ source: SCNSceneSource) -> Any? {
    return source.__entry(withIdentifier: "id", with: SCNNode.self)
}
