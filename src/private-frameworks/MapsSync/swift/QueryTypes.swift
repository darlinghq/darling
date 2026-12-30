// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import MapsSyncShim

// GUESS: mirrors CoreData NSAttributeType values for MapsSyncExpression.returnType.
public enum MapsSyncNSAttributeType: UInt, Sendable {
	case undefined = 0
	case integer16 = 100
	case integer32 = 200
	case integer64 = 300
	case decimal = 400
	case double = 500
	case float = 600
	case string = 700
	case boolean = 800
	case date = 900
	case binaryData = 1000
	case uuid = 1100
	case uri = 1200
	case transformable = 1800
	case objectID = 2000
	case composite = 2100
}

// GUESS: expression descriptor used with MapsSyncDictionaryQueryOptions.
open class MapsSyncExpression: NSObject {
	public let expression: NSExpression
	public let key: String
	public let returnType: MapsSyncNSAttributeType

	public init(expression: NSExpression, key: String, returnType: MapsSyncNSAttributeType) {
		self.expression = expression
		self.key = key
		self.returnType = returnType
		super.init()
	}
}

// GUESS: pagination window (offset, limit) for MapsSyncQueryOptions.
open class MapsSyncRange: NSObject {
	public let offset: Int
	public let limit: Int

	public init(offset: Int, limit: Int) {
		self.offset = offset
		self.limit = limit
		super.init()
	}
}

// GUESS: closed date interval used for MapsSync date queries.
open class MapsSyncDateRange: NSObject {
	public let startDate: Date
	public let endDate: Date

	public init(startDate: Date, endDate: Date) {
		self.startDate = startDate
		self.endDate = endDate
		super.init()
	}
}

// GUESS: a predicate only has to be constructible: MapsSyncStore is always empty, so none is ever evaluated.
open class MapsSyncQueryPredicate: NSObject {
	public static func mapsFavoritesPredicate(
		hidden: Bool,
		includeNearbyTransit: Bool
	) -> MapsSyncQueryPredicate {
		return MapsSyncQueryPredicate(and: [])
	}

	public static func queryPredicate(
		format _: String,
		argumentArray _: [Any]?
	) -> MapsSyncQueryPredicate {
		return MapsSyncQueryPredicate(and: [])
	}

	public static func withFormat(
		_ _: String,
		_ _: CVarArg...
	) -> MapsSyncQueryPredicate {
		return MapsSyncQueryPredicate(and: [])
	}

	public init(
		minLatitude: Double,
		maxLatitude: Double,
		minLongitude: Double,
		maxLongitude: Double
	) {
		super.init()
	}

	public init(or predicates: [MapsSyncQueryPredicate]) {
		super.init()
	}

	public init(and predicates: [MapsSyncQueryPredicate]) {
		super.init()
	}

	public init(mapItem: GEOMapItem, customName: String?) {
		super.init()
	}
}

// GUESS: options passed to MapsSyncRequest fetch/count methods.
open class MapsSyncQueryOptions: NSObject {
	open var predicate: MapsSyncQueryPredicate?
	open var sortDescriptors: [NSSortDescriptor]?
	open var range: MapsSyncRange?
	open var lazyLoad: Bool = false

	public init(
		predicate: MapsSyncQueryPredicate? = nil,
		sortDescriptors: [NSSortDescriptor]? = nil,
		range: MapsSyncRange? = nil
	) {
		self.predicate = predicate
		self.sortDescriptors = sortDescriptors
		self.range = range
		super.init()
	}
}

// GUESS: projection/grouping options for MapsSyncRequest.fetchProperties(options:).
open class MapsSyncDictionaryQueryOptions: NSObject {
	public let propertiesToFetch: [Any]
	public let groupBy: [Any]?
	public let expression: MapsSyncExpression?

	public init(
		propertiesToFetch: [Any],
		groupBy: [Any]?,
		expression: MapsSyncExpression?
	) {
		self.propertiesToFetch = propertiesToFetch
		self.groupBy = groupBy
		self.expression = expression
		super.init()
	}
}
