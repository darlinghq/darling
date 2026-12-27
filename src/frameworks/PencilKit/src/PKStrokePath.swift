// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation

public struct PKStrokePoint {
	var reference: PKStrokePointReference

	public var location: CGPoint { reference.location }
	public var timeOffset: TimeInterval { reference.timeOffset }
	public var size: CGSize { reference.size }
	public var opacity: CGFloat { reference.opacity }
	public var force: CGFloat { reference.force }
	public var azimuth: CGFloat { reference.azimuth }
	public var altitude: CGFloat { reference.altitude }

	public init(location: CGPoint, timeOffset: TimeInterval, size: CGSize, opacity: CGFloat, force: CGFloat, azimuth: CGFloat, altitude: CGFloat) {
		reference = PKStrokePointReference(location: location, timeOffset: timeOffset, size: size, opacity: opacity, force: force,
			azimuth: azimuth, altitude: altitude)
	}

	init(reference: PKStrokePointReference) { self.reference = reference }
}

/// A uniform cubic B-spline. Its elements are the control points.
public struct PKStrokePath: RandomAccessCollection {
	var reference: PKStrokePathReference

	public init() { reference = PKStrokePathReference() }

	public init<T: Sequence>(controlPoints: T, creationDate: Date) where T.Element == PKStrokePoint {
		reference = PKStrokePathReference(controlPoints: controlPoints.map(\.reference), creationDate: creationDate)
	}

	init(reference: PKStrokePathReference) { self.reference = reference }

	public var creationDate: Date { reference.creationDate }

	public var startIndex: Int { 0 }
	public var endIndex: Int { reference.count }
	public subscript(position: Int) -> PKStrokePoint { PKStrokePoint(reference: reference.point(at: position)) }

	public func interpolatedLocation(at parametricValue: CGFloat) -> CGPoint { reference.interpolatedLocation(at: parametricValue) }

	public func interpolatedPoint(at parametricValue: CGFloat) -> PKStrokePoint {
		PKStrokePoint(reference: reference.interpolatedPoint(at: parametricValue))
	}

	public func parametricValue(_ parametricValue: CGFloat, offsetBy step: InterpolatedSlice.Stride) -> CGFloat {
		switch step {
		case .distance(let distance): return reference.parametricValue(parametricValue, offsetByDistance: distance)
		case .time(let time): return reference.parametricValue(parametricValue, offsetByTime: time)
		case .parametricStep(let step): return Swift.min(Swift.max(parametricValue + step, 0), CGFloat(Swift.max(count - 1, 0)))
		}
	}

	/// The points from the start of the range, or of the path, a step apart.
	///
	/// QUIRK: the end of the path is the last point even if it is less than a step away, but the end of a range that stops
	/// earlier is left out (`PKStrokePathReference` includes it). Evidence: black-box observation with the public API on macOS
	/// 26.7.3 (tier 2). Test: tests/src/pencilkit_drawing.swift.
	/// Darling only: a step that does not move forward ends the walk. macOS repeats the first point; it was stopped after 40.
	public func interpolatedPoints(in range: ClosedRange<CGFloat>? = nil, by stride: InterpolatedSlice.Stride) -> InterpolatedSlice {
		InterpolatedSlice(path: self, range: range ?? 0...CGFloat(Swift.max(count - 1, 0)), stride: stride)
	}

	public struct InterpolatedSlice: Sequence {
		public enum Stride {
			case distance(CGFloat)
			case time(TimeInterval)
			case parametricStep(CGFloat)
		}

		let path: PKStrokePath
		let range: ClosedRange<CGFloat>
		let stride: Stride

		public func makeIterator() -> Iterator { Iterator(slice: self, position: path.isEmpty ? nil : Swift.max(range.lowerBound, 0)) }

		public struct Iterator: IteratorProtocol {
			let slice: InterpolatedSlice
			var position: CGFloat?

			public mutating func next() -> PKStrokePoint? {
				guard let value = position, value <= slice.range.upperBound else { return nil }
				let following = slice.path.parametricValue(value, offsetBy: slice.stride)
				position = following - value >= 1e-6 ? following : nil // PK_SPLINE_SMALLEST_STEP
				return slice.path.interpolatedPoint(at: value)
			}
		}
	}
}
