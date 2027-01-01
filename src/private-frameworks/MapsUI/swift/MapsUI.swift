// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import MapsUIShim

// GUESS: base constraint layout container; activate() marks layout active.
public class ConstraintLayout {
	public private(set) var isActive: Bool = false

	public init() {}

	public final func activate() {
		isActive = true
	}
}

// GUESS: pins item edges to container with configurable edges and directional insets.
public class EdgeLayout: ConstraintLayout {
	public let item: any MULayoutItem
	public let container: any MULayoutItem
	public var edges: NSDirectionalRectEdge
	public var insets: NSDirectionalEdgeInsets

	public init(item: any MULayoutItem, container: any MULayoutItem) {
		self.item = item
		self.container = container
		self.edges = .all
		self.insets = NSDirectionalEdgeInsets(top: 0, leading: 0, bottom: 0, trailing: 0)
		super.init()
	}
}

// GUESS: caches a single async provider load shared between preload() and fetch().
public class ItemPreloader<Item> {
	private let provider: () async throws -> Item
	private let lock = NSLock()
	private var inFlightTask: Task<Item, Error>?

	public init(provider: @escaping () async throws -> Item) {
		self.provider = provider
	}

	private func taskForLoad() -> Task<Item, Error> {
		lock.lock()
		defer { lock.unlock() }
		if let existing = inFlightTask {
			return existing
		}
		let load = provider
		let task = Task { try await load() }
		inFlightTask = task
		return task
	}

	public func preload() async {
		let task = taskForLoad()
		_ = try? await task.value
	}

	public func fetch() async throws -> Item {
		try await taskForLoad().value
	}
}

// GUESS: Darling has no GeoServices analytics daemon; conversion events are a no-op.
public class RNGEOConversions {
	public class func captureConversionEvent(
		_ event: GEOUIAction,
		subEvent: GEOUITarget,
		mapItem: (any GEOMapItem)?,
		snapShot: GEOAPUserSessionSnapshot?
	) {
		_ = (event, subEvent, mapItem, snapShot)
	}
}

public extension String {
	var _mapsui_nilIfEmpty: String? {
		isEmpty ? nil : self
	}

	// GUESS: wraps the string in the current locale's quotation delimiters.
	var _mapsui_quotedForLocale: String {
		let locale = Locale.current
		let begin = locale.quotationBeginDelimiter ?? "\""
		let end = locale.quotationEndDelimiter ?? "\""
		return "\(begin)\(self)\(end)"
	}
}
