// SPDX-License-Identifier: GPL-3.0-or-later

import CoreLocation
import MapKit
import SwiftUI

/// A balloon at a place.
@MainActor @preconcurrency
public struct Marker<Label: View>: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	let coordinate: CLLocationCoordinate2D
	var text: Text?
	var glyph: Text?
	var systemImage: String?
	var image: String?
	let label: Label

	// A label that is not text leaves the marker without a title, because MapKit's marker has text only.
	@MainActor @preconcurrency public init(coordinate: CLLocationCoordinate2D, @ViewBuilder label: () -> Label) {
		self.coordinate = coordinate
		self.label = label()
		text = self.label as? Text
	}

	init(coordinate: CLLocationCoordinate2D, text: Text, glyph: Text? = nil, systemImage: String? = nil, image: String? = nil, label: Label) {
		self.coordinate = coordinate
		self.text = text
		self.glyph = glyph
		self.systemImage = systemImage
		self.image = image
		self.label = label
	}

	@MainActor @preconcurrency public init(item: MKMapItem) where Label == Text {
		let name = item.name ?? ""
		self.init(coordinate: item.placemark.coordinate, text: Text(verbatim: name), label: Text(verbatim: name))
	}

	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		let text = text, glyph = glyph
		list.marks.append(.init(
			coordinate: coordinate, title: { text?._resolveText(in: $0) },
			symbol: .marker(glyph: glyph.map { glyph in { glyph._resolveText(in: $0) } }, systemImage: systemImage, image: image),
			traits: traits))
	}
}

extension Marker {
	@MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D) where Label == Text {
		let text = Text(titleKey)
		self.init(coordinate: coordinate, text: text, label: text)
	}

	@MainActor @preconcurrency public init<S>(_ title: S, coordinate: CLLocationCoordinate2D) where Label == Text, S : StringProtocol {
		let text = Text(title)
		self.init(coordinate: coordinate, text: text, label: text)
	}

	@MainActor @preconcurrency public init(_ titleResource: LocalizedStringResource, coordinate: CLLocationCoordinate2D) where Label == Text {
		let text = Text(titleResource)
		self.init(coordinate: coordinate, text: text, label: text)
	}

	@MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Image> {
		let text = Text(titleKey)
		self.init(coordinate: coordinate, text: text, systemImage: systemImage, label: SwiftUI.Label { text } icon: { Image(systemName: systemImage) })
	}

	@MainActor @preconcurrency public init<S>(_ title: S, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Image>, S : StringProtocol {
		let text = Text(title)
		self.init(coordinate: coordinate, text: text, systemImage: systemImage, label: SwiftUI.Label { text } icon: { Image(systemName: systemImage) })
	}

	@MainActor @preconcurrency public init(_ titleResource: LocalizedStringResource, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Image> {
		let text = Text(titleResource)
		self.init(coordinate: coordinate, text: text, systemImage: systemImage, label: SwiftUI.Label { text } icon: { Image(systemName: systemImage) })
	}

	@MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, image: String, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Image> {
		let text = Text(titleKey)
		self.init(coordinate: coordinate, text: text, image: image, label: SwiftUI.Label { text } icon: { Image(image) })
	}

	@MainActor @preconcurrency public init<S>(_ title: S, image: String, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Image>, S : StringProtocol {
		let text = Text(title)
		self.init(coordinate: coordinate, text: text, image: image, label: SwiftUI.Label { text } icon: { Image(image) })
	}

	@MainActor @preconcurrency public init(_ titleResource: LocalizedStringResource, image: String, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Image> {
		let text = Text(titleResource)
		self.init(coordinate: coordinate, text: text, image: image, label: SwiftUI.Label { text } icon: { Image(image) })
	}

	@MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Text> {
		let text = Text(titleKey)
		self.init(coordinate: coordinate, text: text, glyph: monogram, label: SwiftUI.Label { text } icon: { monogram })
	}

	@MainActor @preconcurrency public init<S>(_ title: S, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Text>, S : StringProtocol {
		let text = Text(title)
		self.init(coordinate: coordinate, text: text, glyph: monogram, label: SwiftUI.Label { text } icon: { monogram })
	}

	@MainActor @preconcurrency public init(_ titleResource: LocalizedStringResource, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == SwiftUI.Label<Text, Text> {
		let text = Text(titleResource)
		self.init(coordinate: coordinate, text: text, glyph: monogram, label: SwiftUI.Label { text } icon: { monogram })
	}
}

/// A view at a place.
@MainActor @preconcurrency
public struct Annotation<Label: View, Content: View>: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	let coordinate: CLLocationCoordinate2D
	let anchor: UnitPoint
	let content: Content
	let label: Label

	@MainActor @preconcurrency public init(
		coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label
	) {
		self.coordinate = coordinate
		self.anchor = anchor
		self.content = content()
		self.label = label()
	}

	@MainActor @preconcurrency public init(
		_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, @ViewBuilder content: () -> Content
	) where Label == Text {
		self.init(coordinate: coordinate, anchor: anchor, content: content) { Text(titleKey) }
	}

	@MainActor @preconcurrency public init<S>(
		_ title: S, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, @ViewBuilder content: () -> Content
	) where Label == Text, S: StringProtocol {
		self.init(coordinate: coordinate, anchor: anchor, content: content) { Text(title) }
	}

	@MainActor @preconcurrency public init(
		_ titleResource: LocalizedStringResource, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center,
		@ViewBuilder content: () -> Content
	) where Label == Text {
		self.init(coordinate: coordinate, anchor: anchor, content: content) { Text(titleResource) }
	}

	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		let text = label as? Text
		list.marks.append(.init(coordinate: coordinate, title: { text?._resolveText(in: $0) },
		                        symbol: .view(AnyView(content), anchor: anchor), traits: traits))
	}
}

/// The same with a place for the details of a selected item. Darling does not show details.
extension Annotation {
	@MainActor @preconcurrency public init(
		coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint, @ViewBuilder content: () -> Content,
		@ViewBuilder label: () -> Label
	) {
		self.init(coordinate: coordinate, anchor: anchor, content: content, label: label)
	}

	@MainActor @preconcurrency public init(
		_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint,
		@ViewBuilder content: () -> Content
	) where Label == Text {
		self.init(titleKey, coordinate: coordinate, anchor: anchor, content: content)
	}

	@MainActor @preconcurrency public init<S>(
		_ title: S, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint,
		@ViewBuilder content: () -> Content
	) where Label == Text, S: StringProtocol {
		self.init(title, coordinate: coordinate, anchor: anchor, content: content)
	}

	@MainActor @preconcurrency public init(
		_ titleResource: LocalizedStringResource, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center,
		accessoryAnchor: UnitPoint, @ViewBuilder content: () -> Content
	) where Label == Text {
		self.init(titleResource, coordinate: coordinate, anchor: anchor, content: content)
	}

	@MainActor @preconcurrency public init(
		item: MKMapItem, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint = .center, @ViewBuilder content: () -> Content
	) where Label == Text {
		self.init(coordinate: item.placemark.coordinate, anchor: anchor, content: content) { Text(verbatim: item.name ?? "") }
	}
}
