// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// WeatherDaemon time-series interpolation and extrema reduction.
// GUESS throughout for internal algorithms; implements standard cubic Hermite and
// Fritsch-Carlson monotone cubic interpolation.

@preconcurrency import Foundation

public struct InterpolationElement: Equatable, Hashable, Sendable {
	public let value: Double
	public let date: Date

	public init(value: Double, date: Date) {
		self.value = value
		self.date = date
	}
}

public struct ExtremaResult: Equatable, Hashable, Sendable {
	public let maxValue: Double
	public let maxDate: Date
	public let minValue: Double
	public let minDate: Date

	public init(maxValue: Double, maxDate: Date, minValue: Double, minDate: Date) {
		self.maxValue = maxValue
		self.maxDate = maxDate
		self.minValue = minValue
		self.minDate = minDate
	}
}

// GUESS: accumulates finite samples to track minimum and maximum values with their timestamps.
public final class ExtremaAccumulator {
	private var minValue: Double?
	private var minDate: Date?
	private var maxValue: Double?
	private var maxDate: Date?

	public init() {}

	public func accumulate(value: Double, date: Date) {
		guard value.isFinite else { return }
		if let currentMin = minValue {
			if value < currentMin {
				minValue = value
				minDate = date
			}
		} else {
			minValue = value
			minDate = date
		}
		if let currentMax = maxValue {
			if value > currentMax {
				maxValue = value
				maxDate = date
			}
		} else {
			maxValue = value
			maxDate = date
		}
	}

	public var result: ExtremaResult? {
		guard let minValue, let minDate, let maxValue, let maxDate else {
			return nil
		}
		return ExtremaResult(
			maxValue: maxValue,
			maxDate: maxDate,
			minValue: minValue,
			minDate: minDate
		)
	}
}

private struct PreparedSpline {
	let xs: [Double]
	let ys: [Double]
	let tangents: [Double]

	init(data: [InterpolationElement], mode: MidpointInterpolator.InterpolationMode) throws {
		guard !data.isEmpty else {
			throw MidpointInterpolator.InterpolationError.insufficientData
		}
		for element in data {
			guard element.value.isFinite, element.date.timeIntervalSince1970.isFinite else {
				throw MidpointInterpolator.InterpolationError.nonFiniteInput
			}
		}

		// Sort by timestamp and collapse duplicate timestamps (keeping the latest value).
		let sorted = data.sorted { $0.date.timeIntervalSince1970 < $1.date.timeIntervalSince1970 }
		var xs: [Double] = []
		var ys: [Double] = []
		xs.reserveCapacity(sorted.count)
		ys.reserveCapacity(sorted.count)
		for element in sorted {
			let x = element.date.timeIntervalSince1970
			if let lastX = xs.last, lastX == x {
				ys[ys.count - 1] = element.value
			} else {
				xs.append(x)
				ys.append(element.value)
			}
		}

		self.xs = xs
		self.ys = ys
		let n = xs.count
		guard n >= 3 else {
			self.tangents = []
			return
		}

		var delta = [Double](repeating: 0.0, count: n - 1)
		for k in 0..<(n - 1) {
			let dx = xs[k + 1] - xs[k]
			let slope = (ys[k + 1] - ys[k]) / dx
			delta[k] = slope.isFinite ? slope : 0.0
		}

		var m = [Double](repeating: 0.0, count: n)
		m[0] = delta[0]
		m[n - 1] = delta[n - 2]
		for k in 1..<(n - 1) {
			let sameSign = (delta[k - 1] > 0.0 && delta[k] > 0.0) || (delta[k - 1] < 0.0 && delta[k] < 0.0)
			if mode == .monotoneCubic && !sameSign {
				m[k] = 0.0
			} else {
				let avg = 0.5 * delta[k - 1] + 0.5 * delta[k]
				m[k] = avg.isFinite ? avg : 0.0
			}
		}

		if mode == .monotoneCubic {
			// Overflow-safe Fritsch-Carlson monotonicity clamp using hypot.
			for k in 0..<(n - 1) {
				let d = delta[k]
				if d == 0.0 {
					m[k] = 0.0
					m[k + 1] = 0.0
				} else {
					let r = hypot(m[k], m[k + 1])
					let limit = 3.0 * abs(d)
					if r > limit && r.isFinite && limit.isFinite {
						let scale = limit / r
						m[k] *= scale
						m[k + 1] *= scale
					}
				}
			}
		}

		self.tangents = m
	}

	func evaluate(at targetX: Double) throws -> Double {
		guard targetX.isFinite else {
			throw MidpointInterpolator.InterpolationError.nonFiniteInput
		}
		let n = xs.count
		if n == 1 || targetX <= xs[0] {
			return ys[0]
		}
		if targetX >= xs[n - 1] {
			return ys[n - 1]
		}

		var low = 0
		var high = n - 2
		while low < high {
			let mid = (low + high + 1) / 2
			if xs[mid] <= targetX {
				low = mid
			} else {
				high = mid - 1
			}
		}
		let seg = low
		if targetX == xs[seg] {
			return ys[seg]
		}
		if targetX == xs[seg + 1] {
			return ys[seg + 1]
		}

		let h = xs[seg + 1] - xs[seg]
		let s = (targetX - xs[seg]) / h
		if n == 2 {
			return ys[0] + s * (ys[1] - ys[0])
		}

		let s2 = s * s
		let s3 = s2 * s
		let h00 = 2.0 * s3 - 3.0 * s2 + 1.0
		let h10 = s3 - 2.0 * s2 + s
		let h01 = -2.0 * s3 + 3.0 * s2
		let h11 = s3 - s2

		let val = h00 * ys[seg] + h10 * h * tangents[seg] + h01 * ys[seg + 1] + h11 * h * tangents[seg + 1]
		return val.isFinite ? val : ys[seg] + s * (ys[seg + 1] - ys[seg])
	}
}

public struct MidpointInterpolator {
	public enum InterpolationMode: Equatable, Hashable, Sendable {
		case cubic
		case monotoneCubic
	}

	// GUESS: error cases for invalid interpolation input.
	public enum InterpolationError: Error, Equatable {
		case insufficientData
		case nonFiniteInput
	}

	public init() {}

	/// Interpolates the value at `date` across `data` using cubic Hermite or
	/// Fritsch-Carlson monotone cubic spline interpolation.
	public func interpolationValue(
		data: [InterpolationElement],
		date: Date,
		interpolationMode: InterpolationMode
	) throws -> Double {
		let spline = try PreparedSpline(data: data, mode: interpolationMode)
		return try spline.evaluate(at: date.timeIntervalSince1970)
	}
}

// GUESS: generic time-series reducer; supports ExtremaResult and Double output reductions.
open class WeatherInterpolator<A, B> {
	public init() {}

	public final func reduce(
		_ elements: [InterpolationElement],
		from startDate: Date,
		to endDate: Date,
		clampRange: ClosedRange<Double>?,
		useMonotone: Bool
	) -> B? {
		let startX = startDate.timeIntervalSince1970
		let endX = endDate.timeIntervalSince1970
		guard !elements.isEmpty, startX.isFinite, endX.isFinite, startX <= endX else {
			return nil
		}
		let span = endX - startX
		guard span.isFinite else {
			return nil
		}

		let mode: MidpointInterpolator.InterpolationMode = useMonotone ? .monotoneCubic : .cubic
		guard let spline = try? PreparedSpline(data: elements, mode: mode) else {
			return nil
		}

		// Build uniform sample grid across [startDate, endDate].
		var gridXs: [Double] = [startX]
		if span > 0.0 {
			let steps = 16
			for step in 1..<steps {
				gridXs.append(startX + span * Double(step) / Double(steps))
			}
			gridXs.append(endX)
		}

		if B.self == Double.self {
			var total = 0.0
			for x in gridXs {
				guard let raw = try? spline.evaluate(at: x) else { return nil }
				let clamped = clampRange.map { raw.clamped(to: $0) } ?? raw
				total += clamped
			}
			return (total / Double(gridXs.count)) as? B
		}

		if B.self == ExtremaResult.self {
			var seen = Set<Double>(gridXs)
			var sampleXs = gridXs
			for element in elements {
				let x = element.date.timeIntervalSince1970
				if x >= startX && x <= endX && seen.insert(x).inserted {
					sampleXs.append(x)
				}
			}
			sampleXs.sort()
			let accumulator = ExtremaAccumulator()
			for x in sampleXs {
				guard let raw = try? spline.evaluate(at: x) else { return nil }
				let clamped = clampRange.map { raw.clamped(to: $0) } ?? raw
				accumulator.accumulate(value: clamped, date: Date(timeIntervalSince1970: x))
			}
			return accumulator.result as? B
		}

		return nil
	}
}
