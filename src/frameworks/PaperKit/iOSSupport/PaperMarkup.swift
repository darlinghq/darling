// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The markup document of PaperKit: a page with drawings on it.

import CoreGraphics
import Foundation
import PencilKit
import UIKit

/// The kinds of content that an editor offers. Darling has drawings only, so there is nothing to choose.
public struct FeatureSet: Equatable, Sendable {
	public static var latest: FeatureSet { FeatureSet() }
}

public struct RenderingOptions: Sendable {
	public var darkUserInterfaceStyle: Bool
	public var layoutRightToLeft: Bool

	public init(darkUserInterfaceStyle: Bool = false, layoutRightToLeft: Bool = false) {
		self.darkUserInterfaceStyle = darkUserInterfaceStyle
		self.layoutRightToLeft = layoutRightToLeft
	}
}

public struct PaperMarkup: Equatable, @unchecked Sendable {
	/// A drawing in the document. Copies of the document share its identity; `revision` counts its changes.
	private struct Item {
		let id: UUID
		var revision: Int
		var drawing: PKDrawing { didSet { areas = drawing.strokes.map(\.paintedArea) } }
		/// What each stroke can cover at most.
		private(set) var areas: [CGRect]

		init(id: UUID = UUID(), revision: Int = 0, drawing: PKDrawing, areas: [CGRect]? = nil) {
			self.id = id
			self.revision = revision
			self.drawing = drawing
			self.areas = areas ?? drawing.strokes.map(\.paintedArea)
		}
	}

	private var page: CGRect
	private var items: [Item]
	/// New with every change.
	private var version = UUID()
	/// The same for all copies of a document, also changed ones, and for what is read from its data.
	private var identity = UUID()

	public init(bounds: CGRect) {
		page = bounds
		items = []
	}

	/// QUIRK: every change makes a document unequal to its earlier copies, even one without effect. Only an untouched copy and
	/// what is read from its data are equal. Evidence: black-box observation with the public API on macOS 26.7.3 (tier 2).
	/// Test: tests/src/paperkit_markup.swift.
	public static func == (a: PaperMarkup, b: PaperMarkup) -> Bool { a.version == b.version }

	/// The page. It does not limit the content.
	public var bounds: CGRect {
		get { page }
		set {
			page = newValue
			version = UUID()
		}
	}

	/// Whether one of the documents began as a copy of the other.
	func isCopy(of other: PaperMarkup) -> Bool { identity == other.identity }

	/// This document with only the content that the other one has too, as it is there.
	func common(with other: PaperMarkup?) -> PaperMarkup {
		let theirs = Dictionary(uniqueKeysWithValues: (other?.items ?? []).map { ($0.id, $0) })
		var common = self
		common.items = items.compactMap { theirs[$0.id] }
		if common.items.count != items.count || zip(common.items, items).contains(where: { $0.revision != $1.revision }) { common.version = UUID() }
		return common
	}

	/// The area that the content covers, also outside the page, or `CGRect.null`.
	public var contentsRenderFrame: CGRect { items.reduce(.null) { $0.union($1.drawing.bounds) } }

	/// The text to search for. Drawings have none.
	///
	/// QUIRK: with a drawing it is a line break, without content it is empty. Evidence: black-box observation with the public
	/// API on macOS 26.7.3 (tier 2). Test: tests/src/paperkit_markup.swift.
	public var indexableContent: String? { get async { items.isEmpty ? "" : "\n" } }

	public mutating func append(contentsOf drawing: PKDrawing) {
		if !drawing.strokes.isEmpty { items.append(Item(drawing: drawing)) }
		version = UUID()
	}

	/// Adds the content of the other document at the same place. The page stays as it is.
	///
	/// QUIRK: content that both documents have, because one began as a copy of the other, is not added again. If it was moved in
	/// one of them, the moved one stays, in both directions. Evidence: black-box observation with the public API on macOS 26.7.3
	/// (tier 2); which one stays if both were moved is not measured. Test: tests/src/paperkit_markup.swift.
	public mutating func append(contentsOf other: PaperMarkup) {
		var places = Dictionary(uniqueKeysWithValues: items.enumerated().map { ($1.id, $0) })
		for item in other.items {
			if let place = places[item.id] {
				if item.revision > items[place].revision { items[place] = item }
			} else {
				places[item.id] = items.count
				items.append(item)
			}
		}
		version = UUID()
	}

	/// Moves the content, not the page.
	public mutating func transformContent(_ transform: CGAffineTransform) {
		for i in items.indices {
			items[i].drawing.transform(using: transform)
			items[i].revision &+= 1
		}
		version = UUID()
	}

	/// QUIRK: the content is drawn at its own coordinates, whatever the frame and the direction of the layout. In the dark style
	/// a color gets the opposite lightness: black becomes white, and red stays. Evidence: black-box observation with the public API on macOS
	/// 26.7.3 (tier 2). Test: tests/src/paperkit_markup.swift.
	public func draw(in context: CGContext, frame: CGRect, options: RenderingOptions = RenderingOptions()) async {
		drawNow(in: context, dark: options.darkUserInterfaceStyle)
	}

	func drawNow(in context: CGContext, dark: Bool) {
		// What cannot be seen is left out. A context that does not know its area gives an empty box.
		let box = CGContextGetClipBoundingBox(context)
		let visible = box.isEmpty ? CGRect.infinite : box
		for item in items where item.areas.contains(where: visible.intersects) {
			for (stroke, area) in zip(item.drawing.strokes, item.areas) where area.intersects(visible) { stroke.draw(in: context, dark: dark) }
		}
	}

	// The saved form is Darling's own, a binary property list. The one of macOS is not documented.
	private static let formatKey = "DarlingPaperVersion", format = 1
	private static let largest: CGFloat = 1e12

	public func dataRepresentation() async throws -> Data {
		let saved = [page.origin.x, page.origin.y, page.size.width, page.size.height].map { page.isNull ? Double($0) : Self.limited($0) }
		let plist: [String: Any] = [Self.formatKey: Self.format, "version": version.uuidString, "document": identity.uuidString, "bounds": saved,
			"drawings": items.map { ["id": $0.id.uuidString, "revision": $0.revision, "data": $0.drawing.dataRepresentation()] as [String: Any] }]
		return try PropertyListSerialization.data(fromPropertyList: plist, format: .binary, options: 0)
	}

	public init(dataRepresentation data: Data) throws {
		guard let plist = try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any],
			plist[Self.formatKey] as? Int == Self.format, let version = (plist["version"] as? String).flatMap(UUID.init(uuidString:)),
			let identity = (plist["document"] as? String).flatMap(UUID.init(uuidString:)),
			let numbers = plist["bounds"] as? [Double], numbers.count == 4,
			let saved = plist["drawings"] as? [[String: Any]] else { throw CocoaError(.fileReadCorruptFile) }
		page = CGRect(origin: CGPoint(x: numbers[0], y: numbers[1]), size: CGSize(width: numbers[2], height: numbers[3]))
		// Only the null rectangle has infinite numbers.
		guard page.isNull || numbers.allSatisfy({ abs($0) <= Self.largest }) else { throw CocoaError(.fileReadCorruptFile) }
		// A property list has equal bytes only once, however many drawings name them. They are read once too, and different ones
		// cannot be larger than the data together, unless it is made up. So the work stays in proportion to the size of the data.
		var read: [Data: Item] = [:], left = data.count
		var known = Set<UUID>()
		items = try saved.map {
			guard let id = ($0["id"] as? String).flatMap(UUID.init(uuidString:)), known.insert(id).inserted,
				let revision = $0["revision"] as? Int, revision >= 0, revision < Int.max / 2,
				let bytes = $0["data"] as? Data else { throw CocoaError(.fileReadCorruptFile) }
			if let known = read[bytes] { return Item(id: id, revision: revision, drawing: known.drawing, areas: known.areas) }
			guard bytes.count <= left else { throw CocoaError(.fileReadCorruptFile) }
			left -= bytes.count
			let item = Item(id: id, revision: revision, drawing: try PKDrawing(data: bytes))
			read[bytes] = item
			return item
		}
		self.version = version
		self.identity = identity
	}

	private static func limited(_ value: CGFloat) -> Double {
		if value.isNaN { return 0 }
		return Double(min(max(value, -largest), largest))
	}
}
