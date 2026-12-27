// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The Swift value types of PencilKit. Each holds the immutable Objective-C object of the same name.

import CoreGraphics
import Foundation
// The color and path classes of PKPlatform.h, which are not names of Apple. Aliases have no symbols, so the exported names contain the classes themselves.
#if PENCILKIT_UIKIT
import UIKit
public typealias _PKColor = UIColor
public typealias _PKBezierPath = UIBezierPath
#else
import AppKit
public typealias _PKColor = NSColor
public typealias _PKBezierPath = NSBezierPath
#endif

public struct PKInkingTool {
	public enum InkType: String {
		case pen = "com.apple.ink.pen"
		case pencil = "com.apple.ink.pencil"
		case marker = "com.apple.ink.marker"
		@available(macOS 14.0, *)
		case monoline = "com.apple.ink.monoline"
		@available(macOS 14.0, *)
		case fountainPen = "com.apple.ink.fountainpen"
		@available(macOS 14.0, *)
		case watercolor = "com.apple.ink.watercolor"
		@available(macOS 14.0, *)
		case crayon = "com.apple.ink.crayon"
		@available(macOS 26.0, *)
		case reed = "com.apple.ink.reedcalligraphy"

		public var defaultWidth: CGFloat { PKInkingToolReference.defaultWidth(for: PKInkType(rawValue: rawValue)) }
		public var validWidthRange: ClosedRange<CGFloat> {
			let type = PKInkType(rawValue: rawValue)
			return PKInkingToolReference.minimumWidth(for: type)...PKInkingToolReference.maximumWidth(for: type)
		}
	}
}

public struct PKInk {
	var reference: PKInkReference

	/// An ink of a type that `PKInkingTool.InkType` does not have, which only Objective-C can make, reads as a pen.
	public var inkType: PKInkingTool.InkType {
		get { PKInkingTool.InkType(rawValue: reference.inkType.rawValue) ?? .pen }
		set { self = PKInk(newValue, color: color) }
	}
	public var color: _PKColor {
		get { reference.color }
		// From the reference, so that a type which Swift does not know stays.
		set { reference = PKInkReference(inkType: reference.inkType, color: newValue) }
	}

	public init(_ inkType: PKInkingTool.InkType, color: _PKColor = .black) {
		reference = PKInkReference(inkType: PKInkType(rawValue: inkType.rawValue), color: color)
	}

	init(reference: PKInkReference) { self.reference = reference }
}

public struct PKStroke {
	var reference: PKStrokeReference

	public var ink: PKInk {
		get { PKInk(reference: reference.ink) }
		set { self = PKStroke(ink: newValue, path: path, transform: transform, mask: mask) }
	}
	public var path: PKStrokePath {
		get { PKStrokePath(reference: reference.path) }
		set { self = PKStroke(ink: ink, path: newValue, transform: transform, mask: mask) }
	}
	public var renderBounds: CGRect { reference.renderBounds }
	public var transform: CGAffineTransform {
		get { reference.transform }
		set { self = PKStroke(ink: ink, path: path, transform: newValue, mask: mask) }
	}
	public var mask: _PKBezierPath? {
		get { reference.mask }
		set { self = PKStroke(ink: ink, path: path, transform: transform, mask: newValue) }
	}
	public var maskedPathRanges: [ClosedRange<CGFloat>] { reference.maskedPathRanges.map { $0.lowerBound...$0.upperBound } }

	public init(ink: PKInk, path: PKStrokePath, transform: CGAffineTransform = .identity, mask: _PKBezierPath? = nil) {
		reference = PKStrokeReference(ink: ink.reference, strokePath: path.reference, transform: transform, mask: mask)
	}

	init(reference: PKStrokeReference) { self.reference = reference }
}

extension PKStroke: _ObjectiveCBridgeable {
	public func _bridgeToObjectiveC() -> PKStrokeReference { reference }

	public static func _forceBridgeFromObjectiveC(_ source: PKStrokeReference, result: inout PKStroke?) {
		result = PKStroke(reference: source)
	}

	public static func _conditionallyBridgeFromObjectiveC(_ source: PKStrokeReference, result: inout PKStroke?) -> Bool {
		result = PKStroke(reference: source)
		return true
	}

	public static func _unconditionallyBridgeFromObjectiveC(_ source: PKStrokeReference?) -> PKStroke {
		PKStroke(reference: source!)
	}
}

public struct PKDrawing {
	var reference: PKDrawingReference

	public init() { reference = PKDrawingReference(strokes: []) }

	public init<S: Sequence>(strokes: S) where S.Element == PKStroke {
		reference = PKDrawingReference(strokes: strokes.map(\.reference))
	}

	public init(data: Data) throws { reference = try PKDrawingReference(data: data) }

	public func dataRepresentation() -> Data { reference.dataRepresentation() }

	public var strokes: [PKStroke] {
		get { reference.strokes.map { PKStroke(reference: $0) } }
		set { self = PKDrawing(strokes: newValue) }
	}

	public var bounds: CGRect { reference.bounds }

	public mutating func transform(using transform: CGAffineTransform) { reference = reference.applying(transform) }
	public func transformed(using transform: CGAffineTransform) -> PKDrawing { PKDrawing(reference: reference.applying(transform)) }
	public mutating func append(_ drawing: PKDrawing) { reference = reference.appending(drawing.reference) }
	public func appending(_ drawing: PKDrawing) -> PKDrawing { PKDrawing(reference: reference.appending(drawing.reference)) }

	init(reference: PKDrawingReference) { self.reference = reference }
}

extension PKDrawing: Equatable {
	public static func == (a: PKDrawing, b: PKDrawing) -> Bool { a.reference.isEqual(b.reference) }
}

extension PKDrawing: Codable {
	public init(from decoder: Decoder) throws { try self.init(data: decoder.singleValueContainer().decode(Data.self)) }

	public func encode(to encoder: Encoder) throws {
		var container = encoder.singleValueContainer()
		try container.encode(dataRepresentation())
	}
}

extension PKDrawing: _ObjectiveCBridgeable {
	public func _bridgeToObjectiveC() -> PKDrawingReference { reference }

	public static func _forceBridgeFromObjectiveC(_ source: PKDrawingReference, result: inout PKDrawing?) {
		result = PKDrawing(reference: source)
	}

	public static func _conditionallyBridgeFromObjectiveC(_ source: PKDrawingReference, result: inout PKDrawing?) -> Bool {
		result = PKDrawing(reference: source)
		return true
	}

	public static func _unconditionallyBridgeFromObjectiveC(_ source: PKDrawingReference?) -> PKDrawing {
		source.map { PKDrawing(reference: $0) } ?? PKDrawing()
	}
}
