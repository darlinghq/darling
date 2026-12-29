// SPDX-License-Identifier: GPL-3.0-or-later

import CoreLocation
import MapKit
import SwiftUI

/// What a map shows: markers, annotations and shapes.
@MainActor @preconcurrency
public protocol MapContent {
	associatedtype Body: MapContent
	@MapContentBuilder @MainActor @preconcurrency var body: Self.Body { get }
}

/// Content that adds itself to the list of a map. All other content has a body.
@MainActor protocol PrimitiveMapContent {
	func add(to list: inout MapContentList, _ traits: MapContentTraits)
}

/// What the modifiers around a piece of content say. The innermost value counts.
struct MapContentTraits {
	/// The type of the values that select content of this map. Nil if nothing can be selected.
	var selectionType: (any Hashable.Type)?
	var tag: AnyHashable?
	/// The ids of the elements of each ForEach around the content.
	var ids: [AnyHashable] = []
	var strokeStyle: StrokeStyle?
	var titles: Visibility?
	var subtitles: Visibility?
	var level: MKOverlayLevel?
	var tintColor: Color?
	var fillColor: Color?
	var strokeColor: Color?

	// QUIRK: a tag of another type than the selection is ignored, and a tag further out counts.
	// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui.swift.
	mutating func setTag<V: Hashable>(_ tag: V) {
		if let selectionType, selectionType == V.self { self.tag = AnyHashable(tag) }
	}
}

/// The color that stands for a style on a map, or nil.
// QUIRK: a gradient looks like its first color, Color.gradient like the color that it is made from, and any other
// AnyGradient has no effect. Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui.swift.
// GUESS: any other style looks like the first color in it, or has no effect without one.
// A plain color in an AnyShapeStyle has no effect either, but should: nothing public tells which one it is.
private func color(of style: some ShapeStyle) -> Color? { firstColor(of: style, depth: 6) }

/// Styles keep their colors at different depths.
private func firstColor(of value: Any, depth: Int) -> Color? {
	if let color = value as? Color { return color }
	if let gradient = value as? Gradient { return gradient.stops.first?.color }
	if let any = value as? AnyGradient, let inner = gradient(in: any) {
		// The color itself comes after a lighter one.
		guard let color = inner.stops.last?.color, gradient(in: color.gradient) == inner else { return nil }
		return color
	}
	guard depth > 0 else { return nil }
	return Mirror(reflecting: value).children.lazy.compactMap { firstColor(of: $0.value, depth: depth - 1) }.first
}

private func gradient(in value: Any, depth: Int = 3) -> Gradient? {
	if let gradient = value as? Gradient { return gradient }
	guard depth > 0 else { return nil }
	return Mirror(reflecting: value).children.lazy.compactMap { gradient(in: $0.value, depth: depth - 1) }.first
}

struct MapContentList {
	struct Mark {
		var coordinate: CLLocationCoordinate2D
		var title: (EnvironmentValues) -> String?
		var symbol: Symbol
		var traits: MapContentTraits
	}

	enum Symbol {
		case marker(glyph: ((EnvironmentValues) -> String)?, systemImage: String?, image: String?)
		case view(AnyView, anchor: UnitPoint)
	}

	struct Shape {
		var overlay: any MKOverlay
		var traits: MapContentTraits
	}

	var marks: [Mark] = []
	var shapes: [Shape] = []

	@MainActor mutating func add<C: MapContent>(_ content: C, _ traits: MapContentTraits) {
		if let content = content as? any PrimitiveMapContent {
			content.add(to: &self, traits)
		} else {
			add(content.body, traits)
		}
	}
}

extension Never: MapContent {}

extension MapContent where Body == Never {
	public var body: Never { fatalError("This map content has no body") }
}

@MainActor @preconcurrency
public struct EmptyMapContent: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	public init() {}
	func add(to list: inout MapContentList, _ traits: MapContentTraits) {}
}

@MainActor @frozen @preconcurrency
public struct TupleMapContent<T>: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	public var value: T
	@usableFromInline init(_ value: T) { self.value = value }

	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		for child in Mirror(reflecting: value).children {
			guard let content = child.value as? any MapContent else { continue }
			list.add(content, traits)
		}
	}
}

@MainActor @preconcurrency
public struct _ConditionalMapContent<TrueContent: MapContent, FalseContent: MapContent>: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	enum Storage { case first(TrueContent), second(FalseContent) }
	let storage: Storage

	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		switch storage {
		case .first(let content): list.add(content, traits)
		case .second(let content): list.add(content, traits)
		}
	}
}

extension Optional: MapContent where Wrapped: MapContent {
	public typealias Body = Never
}

extension Optional: PrimitiveMapContent where Wrapped: MapContent {
	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		if let self { list.add(self, traits) }
	}
}

/// Content of any type.
@MainActor @preconcurrency
public struct AnyMapContent: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	let content: any MapContent
	public init<Content: MapContent>(_ content: Content) { self.content = content }
	func add(to list: inout MapContentList, _ traits: MapContentTraits) { list.add(content, traits) }
}

@resultBuilder
public struct MapContentBuilder {
	@MainActor public static func buildExpression<Content: MapContent>(_ content: Content) -> Content { content }
	@MainActor public static func buildBlock() -> EmptyMapContent { EmptyMapContent() }
	@MainActor public static func buildBlock<C: MapContent>(_ content: C) -> C { content }
	@MainActor public static func buildBlock<each Content: MapContent>(_ content: repeat each Content) -> TupleMapContent<(repeat each Content)> {
		TupleMapContent((repeat each content))
	}
	@MainActor public static func buildIf<Content: MapContent>(_ content: Content?) -> Content? { content }
	@MainActor public static func buildEither<TrueContent, FalseContent>(first: TrueContent) -> _ConditionalMapContent<TrueContent, FalseContent> {
		_ConditionalMapContent(storage: .first(first))
	}
	@MainActor public static func buildEither<TrueContent, FalseContent>(second: FalseContent) -> _ConditionalMapContent<TrueContent, FalseContent> {
		_ConditionalMapContent(storage: .second(second))
	}
	@MainActor public static func buildLimitedAvailability(_ content: any MapContent) -> some MapContent { AnyMapContent(content) }
}

/// Content with a value that applies where the content itself does not set one.
struct ModifiedMapContent<Content: MapContent>: MapContent, PrimitiveMapContent {
	typealias Body = Never
	let content: Content
	let change: (inout MapContentTraits) -> Void

	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		var changed = traits
		change(&changed)
		list.add(content, changed)
	}
}

extension MapContent {
	func with(_ change: @escaping (inout MapContentTraits) -> Void) -> some MapContent { ModifiedMapContent(content: self, change: change) }

	@MainActor @preconcurrency public func tag<V: Hashable>(_ tag: V) -> some MapContent { with { $0.setTag(tag) } }

	@MainActor @preconcurrency public func tint<S: ShapeStyle>(_ tint: S) -> some MapContent { with { $0.tintColor = color(of: tint) ?? $0.tintColor } }

	@MainActor @preconcurrency public func foregroundStyle(_ content: some ShapeStyle) -> some MapContent {
		with { $0.fillColor = color(of: content) ?? $0.fillColor }
	}

	@MainActor @preconcurrency public func stroke(_ content: some ShapeStyle, lineWidth: CGFloat = 1) -> some MapContent {
		stroke(content, style: StrokeStyle(lineWidth: lineWidth))
	}

	@MainActor @preconcurrency public func stroke(_ content: some ShapeStyle, style: StrokeStyle) -> some MapContent {
		with {
			$0.strokeColor = color(of: content) ?? $0.strokeColor
			$0.strokeStyle = style
		}
	}

	@MainActor @preconcurrency public func stroke(lineWidth: CGFloat = 1) -> some MapContent { strokeStyle(style: StrokeStyle(lineWidth: lineWidth)) }
	@MainActor @preconcurrency public func strokeStyle(style: StrokeStyle) -> some MapContent { with { $0.strokeStyle = style } }
	@MainActor @preconcurrency public func annotationTitles(_ visibility: Visibility) -> some MapContent { with { $0.titles = visibility } }
	@MainActor @preconcurrency public func annotationSubtitles(_ visibility: Visibility) -> some MapContent { with { $0.subtitles = visibility } }
	@MainActor @preconcurrency public func mapOverlayLevel(level: MKOverlayLevel) -> some MapContent { with { $0.level = level } }
}
