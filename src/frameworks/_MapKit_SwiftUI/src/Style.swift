// SPDX-License-Identifier: GPL-3.0-or-later

import MapKit
import SwiftUI

public struct PointOfInterestCategories {
	let filter: MKPointOfInterestFilter

	public static var all: PointOfInterestCategories { PointOfInterestCategories(filter: .includingAll) }
	public static var excludingAll: PointOfInterestCategories { PointOfInterestCategories(filter: .excludingAll) }
	public static func including(_ categories: [MKPointOfInterestCategory]) -> PointOfInterestCategories {
		PointOfInterestCategories(filter: MKPointOfInterestFilter(including: categories))
	}
	public static func including(_ categories: MKPointOfInterestCategory...) -> PointOfInterestCategories { including(categories) }
	public static func excluding(_ categories: [MKPointOfInterestCategory]) -> PointOfInterestCategories {
		PointOfInterestCategories(filter: MKPointOfInterestFilter(excluding: categories))
	}
	public static func excluding(_ categories: MKPointOfInterestCategory...) -> PointOfInterestCategories { excluding(categories) }
}

/// The look of a map. It is a configuration of the map view.
public struct MapStyle {
	public struct Elevation {
		let style: MKMapConfiguration.ElevationStyle
		// Automatic is flat: Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui.swift.
		public static var automatic: Elevation { Elevation(style: .flat) }
		public static var flat: Elevation { Elevation(style: .flat) }
		public static var realistic: Elevation { Elevation(style: .realistic) }
	}

	public struct StandardEmphasis {
		let style: MKStandardMapConfiguration.EmphasisStyle
		public static var automatic: StandardEmphasis { StandardEmphasis(style: .default) }
		public static var muted: StandardEmphasis { StandardEmphasis(style: .muted) }
	}

	let configuration: MKMapConfiguration

	public static var standard: MapStyle { standard() }
	public static var hybrid: MapStyle { hybrid() }
	public static var imagery: MapStyle { imagery() }

	public static func standard(elevation: Elevation = .automatic, emphasis: StandardEmphasis = .automatic,
	                            pointsOfInterest: PointOfInterestCategories = .all, showsTraffic: Bool = false) -> MapStyle {
		let configuration = MKStandardMapConfiguration(elevationStyle: elevation.style, emphasisStyle: emphasis.style)
		configuration.pointOfInterestFilter = pointsOfInterest.filter
		configuration.showsTraffic = showsTraffic
		return MapStyle(configuration: configuration)
	}

	public static func hybrid(elevation: Elevation = .automatic, pointsOfInterest: PointOfInterestCategories = .all,
	                          showsTraffic: Bool = false) -> MapStyle {
		let configuration = MKHybridMapConfiguration(elevationStyle: elevation.style)
		configuration.pointOfInterestFilter = pointsOfInterest.filter
		configuration.showsTraffic = showsTraffic
		return MapStyle(configuration: configuration)
	}

	public static func imagery(elevation: Elevation = .automatic) -> MapStyle {
		MapStyle(configuration: MKImageryMapConfiguration(elevationStyle: elevation.style))
	}
}

struct MapStyleKey: EnvironmentKey { static var defaultValue: MapStyle { .standard } }

struct MapCameraActionsKey: EnvironmentKey {
	static var defaultValue: [MapCameraAction] { [] }
}

struct MapCameraAction {
	let isContinuous: Bool
	let action: @MainActor (MapCameraUpdateContext) -> Void
}

extension EnvironmentValues {
	var mapStyle: MapStyle {
		get { self[MapStyleKey.self] }
		set { self[MapStyleKey.self] = newValue }
	}

	var mapCameraActions: [MapCameraAction] {
		get { self[MapCameraActionsKey.self] }
		set { self[MapCameraActionsKey.self] = newValue }
	}
}

extension View {
	/// Sets the style of the maps in this view. The innermost style counts.
	@MainActor @preconcurrency public func mapStyle(_ value: MapStyle) -> some View {
		environment(\.mapStyle, value)
	}

	@MainActor @preconcurrency public func onMapCameraChange(
		frequency: MapCameraUpdateFrequency = .onEnd, _ action: @escaping (MapCameraUpdateContext) -> Void
	) -> some View {
		transformEnvironment(\.mapCameraActions) { $0.append(MapCameraAction(isContinuous: frequency.continuously, action: action)) }
	}

	@MainActor @preconcurrency public func onMapCameraChange(
		frequency: MapCameraUpdateFrequency = .onEnd, _ action: @escaping () -> Void
	) -> some View {
		transformEnvironment(\.mapCameraActions) { $0.append(MapCameraAction(isContinuous: frequency.continuously) { _ in action() }) }
	}
}
