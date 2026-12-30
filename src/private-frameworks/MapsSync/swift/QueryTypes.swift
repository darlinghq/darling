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

// GUESS: structured predicate supporting in-memory evaluation for MapsSync requests.
open class MapsSyncQueryPredicate: NSObject {
	internal enum Kind {
		case favorites(hidden: Bool, includeNearbyTransit: Bool)
		case format
		case bounds(minLat: Double, maxLat: Double, minLon: Double, maxLon: Double)
		case and([MapsSyncQueryPredicate])
		case or([MapsSyncQueryPredicate])
		case mapItem(GEOMapItem, String?)
	}

	internal let kind: Kind

	internal init(kind: Kind) {
		self.kind = kind
		super.init()
	}

	public static func mapsFavoritesPredicate(
		hidden: Bool,
		includeNearbyTransit: Bool
	) -> MapsSyncQueryPredicate {
		return MapsSyncQueryPredicate(
			kind: .favorites(hidden: hidden, includeNearbyTransit: includeNearbyTransit)
		)
	}

	public static func queryPredicate(
		format _: String,
		argumentArray _: [Any]?
	) -> MapsSyncQueryPredicate {
		return MapsSyncQueryPredicate(kind: .format)
	}

	public static func withFormat(
		_ _: String,
		_ _: CVarArg...
	) -> MapsSyncQueryPredicate {
		return MapsSyncQueryPredicate(kind: .format)
	}

	public init(
		minLatitude: Double,
		maxLatitude: Double,
		minLongitude: Double,
		maxLongitude: Double
	) {
		self.kind = .bounds(
			minLat: minLatitude,
			maxLat: maxLatitude,
			minLon: minLongitude,
			maxLon: maxLongitude
		)
		super.init()
	}

	public init(or predicates: [MapsSyncQueryPredicate]) {
		self.kind = .or(predicates)
		super.init()
	}

	public init(and predicates: [MapsSyncQueryPredicate]) {
		self.kind = .and(predicates)
		super.init()
	}

	public init(mapItem: GEOMapItem, customName: String?) {
		self.kind = .mapItem(mapItem, customName)
		super.init()
	}

	internal func matches(_ object: MapsSyncObject) -> Bool {
		switch kind {
		case let .favorites(hidden, includeNearbyTransit):
			guard let fav = object as? FavoriteItem else {
				return true
			}
			if fav.hidden != hidden {
				return false
			}
			if !includeNearbyTransit && fav.type == FavoriteItemType.transitLine.rawValue {
				return false
			}
			return true
		case let .bounds(minLat, maxLat, minLon, maxLon):
			guard let fav = object as? FavoriteItem else {
				return true
			}
			guard let lat = fav.latitude?.doubleValue, let lon = fav.longitude?.doubleValue else {
				return false
			}
			return lat >= minLat && lat <= maxLat && lon >= minLon && lon <= maxLon
		case let .and(children):
			return children.allSatisfy { $0.matches(object) }
		case let .or(children):
			return children.contains { $0.matches(object) }
		case let .mapItem(item, customName):
			if let target = customName {
				if let fav = object as? FavoriteItem {
					return fav.customName == target
				}
				if let place = object as? CollectionPlaceItem {
					return place.customName == target
				}
				return false
			}
			let targetObj = item as AnyObject
			if let fav = object as? FavoriteItem {
				return fav.mapItemStorage === targetObj
			}
			if let place = object as? CollectionPlaceItem {
				return place.mapItemStorage === targetObj
			}
			if let visited = object as? VisitedLocation {
				return visited.mapItemStorage === targetObj
			}
			if let cached = object as? CachedMapItemStorage {
				return cached.mapItemStorage === targetObj
			}
			return false
		case .format:
			return true
		}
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
