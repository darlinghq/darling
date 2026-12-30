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

import Foundation
import simd

/// An axis-aligned 3D bounding box defined by minimum and maximum corners.
@available(macOS 10.15, iOS 13.0, *)
@_originallyDefinedIn(module: "RealityKit", macOS 10.15)
@frozen
public struct BoundingBox: Equatable, Hashable, Sendable {
    public var min: SIMD3<Float>
    public var max: SIMD3<Float>

    public init() {
        self.min = SIMD3<Float>(repeating: .infinity)
        self.max = SIMD3<Float>(repeating: -.infinity)
    }

    public init(min: SIMD3<Float>, max: SIMD3<Float>) {
        self.min = min
        self.max = max
    }

    public var isEmpty: Bool {
        min.x > max.x || min.y > max.y || min.z > max.z
    }

    public var center: SIMD3<Float> {
        guard !isEmpty else { return .zero }
        return (min + max) * 0.5
    }

    public var extents: SIMD3<Float> {
        guard !isEmpty else { return .zero }
        return max - min
    }

    public var boundingRadius: Float {
        guard !isEmpty else { return 0 }
        return simd_length(extents) * 0.5
    }

    public func union(_ other: BoundingBox) -> BoundingBox {
        if isEmpty { return other }
        if other.isEmpty { return self }
        return BoundingBox(min: simd_min(min, other.min), max: simd_max(max, other.max))
    }

    public func union(_ point: SIMD3<Float>) -> BoundingBox {
        if isEmpty { return BoundingBox(min: point, max: point) }
        return BoundingBox(min: simd_min(min, point), max: simd_max(max, point))
    }
}

@available(macOS 12.0, iOS 15.0, *)
extension BoundingBox: Codable {
    private enum CodingKeys: String, CodingKey {
        case min
        case max
    }

    public init(from decoder: Decoder) throws {
        let container = try decoder.container(keyedBy: CodingKeys.self)
        let min = try container.decode(SIMD3<Float>.self, forKey: .min)
        let max = try container.decode(SIMD3<Float>.self, forKey: .max)
        self.init(min: min, max: max)
    }

    public func encode(to encoder: Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        try container.encode(min, forKey: .min)
        try container.encode(max, forKey: .max)
    }
}
