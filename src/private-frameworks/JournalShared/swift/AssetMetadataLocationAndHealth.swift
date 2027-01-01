// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Location, map, photo library, workout, and motion activity AssetMetadata models
// for JournalShared (Wave 1B). GUESS throughout where inferred from dynamic imports.

import CoreGraphics
import CoreLocation
@preconcurrency import Foundation

// MARK: - Visit, Map & Photo Library Metadata

public struct VisitAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let id: String
	public let placeName: String?
	public let city: String?
	public let typeOfPlace: String?
	public let visitStartTime: Date?
	public let visitEndTime: Date?
	public let createdDate: Date?
	public let latitude: Double?
	public let longitude: Double?
	public let styleData: Data?
	public let mapItemData: Data?
	public let isWork: Bool?
	public let confidenceLevel: Double?
	public let horizontalAccuracy: Double?
	public let assetSource: AssetSource?

	public init(
		placeName: String?,
		city: String?,
		typeOfPlace: String?,
		visitStartTime: Date?,
		visitEndTime: Date?,
		createdDate: Date?,
		latitude: Double?,
		longitude: Double?,
		styleData: Data?,
		mapItemData: Data?,
		isWork: Bool?,
		confidenceLevel: Double?,
		horizontalAccuracy: Double?,
		assetSource: AssetSource?
	) {
		// GUESS: deterministic identifier across place, city, finite coordinates, and timestamps.
		let latPart = latitude.flatMap { $0.isFinite ? String($0) : nil } ?? ""
		let lonPart = longitude.flatMap { $0.isFinite ? String($0) : nil } ?? ""
		let startPart = visitStartTime.map { String($0.timeIntervalSince1970) } ?? ""
		let createdPart = createdDate.map { String($0.timeIntervalSince1970) } ?? ""
		self.id = "\(placeName ?? "")|\(city ?? "")|\(latPart),\(lonPart)|\(startPart)|\(createdPart)"
		self.placeName = placeName
		self.city = city
		self.typeOfPlace = typeOfPlace
		self.visitStartTime = visitStartTime
		self.visitEndTime = visitEndTime
		self.createdDate = createdDate
		self.latitude = latitude
		self.longitude = longitude
		self.styleData = styleData
		self.mapItemData = mapItemData
		self.isWork = isWork
		self.confidenceLevel = confidenceLevel
		self.horizontalAccuracy = horizontalAccuracy
		self.assetSource = assetSource
	}
}

public struct GenericMapAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let visitsData: VisitAssetMetadata?

	public init(visitsData: VisitAssetMetadata?) {
		self.visitsData = visitsData
	}
}

public struct MultiPinMapAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let visitsData: [VisitAssetMetadata]?
	public let mapCameraData: Data?
	public var isSlim: Bool?
	public let revision: Int?

	public init(
		visitsData: [VisitAssetMetadata]?,
		mapCameraData: Data?,
		isSlim: Bool?,
		revision: Int?
	) {
		self.visitsData = visitsData
		self.mapCameraData = mapCameraData
		self.isSlim = isSlim
		self.revision = revision
	}
}

public struct PhotoLibraryAssetMetadata: AssetMetadata, Croppable, Codable, Equatable, Hashable, Sendable {
	public let assetIdentifier: String?
	public let date: Date?
	public let placeName: String?
	public let latitude: Double?
	public let longitude: Double?
	public let size: CGSize?
	public let squareCropRect: String?
	public let landscapeCropRect: String?
	public let portraitCropRect: String?

	public init(
		assetIdentifier: String?,
		date: Date?,
		placeName: String?,
		latitude: Double?,
		longitude: Double?,
		size: CGSize?,
		squareCropRect: String?,
		landscapeCropRect: String?,
		portraitCropRect: String?
	) {
		self.assetIdentifier = assetIdentifier
		self.date = date
		self.placeName = placeName
		self.latitude = latitude
		self.longitude = longitude
		self.size = size
		self.squareCropRect = squareCropRect
		self.landscapeCropRect = landscapeCropRect
		self.portraitCropRect = portraitCropRect
	}
}

// MARK: - Workout & Motion Activity Metadata

public struct WorkoutIconAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let type: String?
	public let duration: Double?
	public let startTime: Date?
	public let endTime: Date?
	public let mindfulnessHeartRate: Double?
	public let caloriesBurnt: Double?
	public let calories: String?
	public let distance: String?
	public let numberOfWorkouts: Int?
	public let totalGroupWorkoutDuration: Double?
	public let groupWorkoutStartDates: [Date]?
	public let groupWorkoutEndDates: [Date]?
	public let averageGroupHeartRateBPM: Double?
	public let totalGroupWorkoutCaloriesBurnt: Double?
	public let totalGroupWorkoutCaloriesBurntWithUnit: String?

	public init(
		type: String?,
		duration: Double?,
		startTime: Date?,
		endTime: Date?,
		mindfulnessHeartRate: Double?,
		caloriesBurnt: Double?,
		calories: String?,
		distance: String?,
		numberOfWorkouts: Int?,
		totalGroupWorkoutDuration: Double?,
		groupWorkoutStartDates: [Date]?,
		groupWorkoutEndDates: [Date]?,
		averageGroupHeartRateBPM: Double?,
		totalGroupWorkoutCaloriesBurnt: Double?,
		totalGroupWorkoutCaloriesBurntWithUnit: String?
	) {
		self.type = type
		self.duration = duration
		self.startTime = startTime
		self.endTime = endTime
		self.mindfulnessHeartRate = mindfulnessHeartRate
		self.caloriesBurnt = caloriesBurnt
		self.calories = calories
		self.distance = distance
		self.numberOfWorkouts = numberOfWorkouts
		self.totalGroupWorkoutDuration = totalGroupWorkoutDuration
		self.groupWorkoutStartDates = groupWorkoutStartDates
		self.groupWorkoutEndDates = groupWorkoutEndDates
		self.averageGroupHeartRateBPM = averageGroupHeartRateBPM
		self.totalGroupWorkoutCaloriesBurnt = totalGroupWorkoutCaloriesBurnt
		self.totalGroupWorkoutCaloriesBurntWithUnit = totalGroupWorkoutCaloriesBurntWithUnit
	}
}

private struct SerializableRoutePoint: Codable, Equatable, Hashable, Sendable {
	let latitude: Double
	let longitude: Double
	let altitude: Double
	let horizontalAccuracy: Double
	let verticalAccuracy: Double
	let timestamp: Date
	let course: Double
	let speed: Double
}

public struct WorkoutRouteAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	private let routeData: Data?
	public let type: String?
	public let duration: Double?
	public let startTime: Date?
	public let endTime: Date?
	public let mindfulnessHeartRate: Double?
	public let caloriesBurnt: Double?
	public let calories: String?
	public let distance: String?

	// GUESS: JSON-serializes valid CLLocation waypoints with deterministic sorted keys.
	public init(
		route: [CLLocation]?,
		type: String?,
		duration: Double?,
		startTime: Date?,
		endTime: Date?,
		mindfulnessHeartRate: Double?,
		caloriesBurnt: Double?,
		calories: String?,
		distance: String?
	) {
		if let route {
			let points = route.compactMap { loc -> SerializableRoutePoint? in
				let coord = loc.coordinate
				guard coord.latitude.isFinite,
				      coord.longitude.isFinite,
				      CLLocationCoordinate2DIsValid(coord) else {
					return nil
				}
				let rawTimestamp: Date? = loc.timestamp
				let safeTimestamp: Date
				if let ts = rawTimestamp, ts.timeIntervalSinceReferenceDate.isFinite {
					safeTimestamp = ts
				} else {
					safeTimestamp = Date(timeIntervalSince1970: 0)
				}
				return SerializableRoutePoint(
					latitude: coord.latitude,
					longitude: coord.longitude,
					altitude: loc.altitude.isFinite ? loc.altitude : 0.0,
					horizontalAccuracy: loc.horizontalAccuracy.isFinite ? loc.horizontalAccuracy : -1.0,
					verticalAccuracy: loc.verticalAccuracy.isFinite ? loc.verticalAccuracy : -1.0,
					timestamp: safeTimestamp,
					course: loc.course.isFinite ? loc.course : -1.0,
					speed: loc.speed.isFinite ? loc.speed : -1.0
				)
			}
			let encoder = JSONEncoder()
			encoder.outputFormatting = .sortedKeys
			self.routeData = try? encoder.encode(points)
		} else {
			self.routeData = nil
		}
		self.type = type
		self.duration = duration
		self.startTime = startTime
		self.endTime = endTime
		self.mindfulnessHeartRate = mindfulnessHeartRate
		self.caloriesBurnt = caloriesBurnt
		self.calories = calories
		self.distance = distance
	}

	public func deserializedRouteData() -> [CLLocation]? {
		guard let routeData,
		      let points = try? JSONDecoder().decode([SerializableRoutePoint].self, from: routeData) else {
			return nil
		}
		return points.compactMap { pt -> CLLocation? in
			let coord = CLLocationCoordinate2D(latitude: pt.latitude, longitude: pt.longitude)
			guard pt.latitude.isFinite,
			      pt.longitude.isFinite,
			      CLLocationCoordinate2DIsValid(coord) else {
				return nil
			}
			return CLLocation(
				coordinate: coord,
				altitude: pt.altitude.isFinite ? pt.altitude : 0.0,
				horizontalAccuracy: pt.horizontalAccuracy.isFinite ? pt.horizontalAccuracy : -1.0,
				verticalAccuracy: pt.verticalAccuracy.isFinite ? pt.verticalAccuracy : -1.0,
				course: pt.course.isFinite ? pt.course : -1.0,
				speed: pt.speed.isFinite ? pt.speed : -1.0,
				timestamp: pt.timestamp
			)
		}
	}
}

public struct MotionActivityAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let activityType: String
	public let activityTypeEnum: MotionActivityTypeEnum?
	public let localizedActivityName: String?
	public let steps: String?
	public let startTime: Date?
	public let endTime: Date?

	public init(
		activityType: String,
		activityTypeEnum: MotionActivityTypeEnum?,
		localizedActivityName: String?,
		steps: String?,
		startTime: Date?,
		endTime: Date?
	) {
		self.activityType = activityType
		self.activityTypeEnum = activityTypeEnum
		self.localizedActivityName = localizedActivityName
		self.steps = steps
		self.startTime = startTime
		self.endTime = endTime
	}
}
