// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Draws the strokes of a document. The texture of an ink is left out.

import CoreGraphics
import Foundation
import PencilKit
import UIKit

extension PKStroke {
	/// A box around everything that draw() can fill. The curve never leaves the box of its control points.
	var paintedArea: CGRect {
		guard let first = path.first else { return .null }
		var low = first.location, high = low, reach: CGFloat = 0
		for point in path {
			low = CGPoint(x: min(low.x, point.location.x), y: min(low.y, point.location.y))
			high = CGPoint(x: max(high.x, point.location.x), y: max(high.y, point.location.y))
			reach = max(reach, abs(point.size.width) + abs(point.size.height))
		}
		return CGRect(x: low.x, y: low.y, width: high.x - low.x, height: high.y - low.y).insetBy(dx: -reach - 1, dy: -reach - 1).applying(transform)
	}

	/// Fills the area that the tip passes over. It is one path, so that a color which is not opaque does not add up where
	/// parts of the stroke meet.
	func draw(in context: CGContext, dark: Bool) {
		guard !path.isEmpty else { return }
		context.saveGState()
		defer { context.restoreGState() }
		context.concatenate(transform)
		if let mask {
			if mask.isEmpty { return }
			context.addPath(mask.cgPath)
			context.clip(using: mask.usesEvenOddFillRule ? .evenOdd : .winding)
		}
		CGContextSetFillColorWithColor(context, (dark ? ink.color.inDarkStyle : ink.color).cgColor)
		// At most a fifth of a pixel, in the coordinates of the stroke.
		let scale = CGContextGetCTM(context), step = 0.2 / max(1, hypot(scale.a, scale.b), hypot(scale.c, scale.d))
		var last: [CGPoint]?, skipped: [CGPoint]?
		for point in path.interpolatedPoints(by: .parametricStep(0.125)) {
			let tip = ink.inkType.outline(at: point)
			if tip.isEmpty {
				last = nil
				skipped = nil
				continue
			}
			// A step that nobody can see is left out, but not the last one.
			if let last, zip(tip, last).allSatisfy({ abs($0.x - $1.x) < step && abs($0.y - $1.y) < step }) {
				skipped = tip
				continue
			}
			context.add(hullOf: tip + (last ?? []))
			last = tip
			skipped = nil
		}
		if let skipped, let last { context.add(hullOf: skipped + last) }
		context.fillPath(using: .winding)
	}
}

private extension PKInkingTool.InkType {
	/// The corners of the tip at a point: a rectangle turned by the azimuth for the flat tips, else round.
	///
	/// QUIRK: to each side a stroke reaches a share of the width of its points that depends on the ink. The pens lose 1.8 first,
	/// and draw nothing below that. The height of a point does not matter for a pen. Evidence: black-box observation with the
	/// public API on macOS 26.7.3 (tier 2), for the sizes 4, 10 and 20 with azimuth 0, and for thin lines of the pen. Turned
	/// tips, and the height for other inks, are guesses. Test: tests/src/paperkit_markup.swift.
	func outline(at point: PKStrokePoint) -> [CGPoint] {
		let width = point.size.width, height = point.size.height, at = point.location
		let along, across: CGFloat
		switch self {
		case .marker: (along, across) = (0.75 * height, 0.28 * width)
		case .fountainPen:
			if width < 1.8 { return [] }
			(along, across) = (max(height - 1.8, 0.06), max(width - 1.8, 0.06) / 4)
		case .reed: (along, across) = (height, 0.12 * width)
		case .pen, .monoline: return width < 1.8 ? [] : round(at, max(width - 1.8, 0.06))
		default: return round(at, 0.9 * width)
		}
		let c = cos(point.azimuth), s = sin(point.azimuth)
		return [(along, across), (-along, across), (-along, -across), (along, -across)].map {
			CGPoint(x: at.x + $0.0 * c - $0.1 * s, y: at.y + $0.0 * s + $0.1 * c)
		}
	}

	private func round(_ at: CGPoint, _ radius: CGFloat) -> [CGPoint] {
		(0..<24).map { i in
			let angle = CGFloat(i) * .pi / 12
			return CGPoint(x: at.x + radius * cos(angle), y: at.y + radius * sin(angle))
		}
	}
}

private extension CGContext {
	/// Adds the smallest polygon without dents around the points, always in the same direction, so that polygons add up.
	func add(hullOf points: [CGPoint]) {
		let sorted = points.sorted { ($0.x, $0.y) < ($1.x, $1.y) }
		func chain(_ points: some Sequence<CGPoint>) -> [CGPoint] {
			var hull: [CGPoint] = []
			for p in points {
				while hull.count > 1 {
					let a = hull[hull.count - 2], b = hull[hull.count - 1]
					if (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x) > 0 { break }
					hull.removeLast()
				}
				hull.append(p)
			}
			return hull.dropLast()
		}
		let hull = chain(sorted) + chain(sorted.reversed())
		guard hull.count > 2 else { return }
		move(to: hull[0])
		for p in hull.dropFirst() { addLine(to: p) }
		CGContextClosePath(self)
	}
}

private extension UIColor {
	/// The same hue with the opposite lightness, which gives all measured colors: black and white change places, red and blue stay.
	var inDarkStyle: UIColor {
		var red: CGFloat = 0, green: CGFloat = 0, blue: CGFloat = 0, alpha: CGFloat = 0
		guard getRed(&red, green: &green, blue: &blue, alpha: &alpha) else { return self }
		let shift = 1 - max(red, green, blue) - min(red, green, blue)
		return UIColor(red: red + shift, green: green + shift, blue: blue + shift, alpha: alpha)
	}
}
