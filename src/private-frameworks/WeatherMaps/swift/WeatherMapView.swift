// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import os
import SwiftUI
import WeatherCore

private let mapViewStub: Void = os_log("WeatherMap is a stub: no map is drawn, no delegate event is sent", log: Logger.map.logObject)

public struct WeatherMap: View {
	// GUESS: the cases, from the parameter names of the array initializer, and their order in it.
	public enum Options: Equatable, Hashable, Sendable {
		case hideScale(Bool)
		case controlsLoadDelay(Double)
		case controlsFadeOnResize(Bool)
		case controlsHidden(Bool)
		case forceOverlayPaused(Bool)
		case isUserInteractionEnabled(Bool)
	}

	public enum LocationAction: Equatable, Sendable {
		case none
		case dismiss
		case addLocation(WeatherCore.Location)
		case openLocationInMaps(WeatherCore.Location)
		case viewLocation(WeatherCore.Location)
	}

	public enum Event: Equatable, Sendable {
		public enum Overlay: Equatable, Sendable {
			case willStartLoadingTiles
			case didFinishLoadingTiles(success: Bool)
			case remove(WeatherMapOverlayKind, WeatherMapSessionStatistics, WeatherMapStallStatistics)
		}

		case willStartLoading
		case didFinishLoading(success: Bool)
		case loadingWasInterruptedByUserInteraction
		case overlay(Overlay)

		public static func == (lhs: Event, rhs: Event) -> Bool {
			switch (lhs, rhs) {
			case (.willStartLoading, .willStartLoading):
				return true
			case (.didFinishLoading(let a), .didFinishLoading(let b)):
				return a == b
			case (.loadingWasInterruptedByUserInteraction, .loadingWasInterruptedByUserInteraction):
				return true
			case (.overlay(let a), .overlay(let b)):
				return a == b
			default:
				return false
			}
		}
	}

	public let displayMode: WeatherMapDisplayMode
	public let overlayKind: WeatherMapOverlayKind

	// Stub: a clear colour. The environment values set by the modifiers below are stored and never read, and
	// the delegate gets no event.
	public var body: some View {
		_ = mapViewStub
		return Color.clear
	}
}

extension Array where Element == WeatherMap.Options {
	public init(
		hideScale: Bool? = nil,
		controlsLoadDelay: Double? = nil,
		controlsFadeOnResize: Bool? = nil,
		controlsHidden: Bool? = nil,
		forceOverlayPaused: Bool? = nil,
		isUserInteractionEnabled: Bool? = nil
	) {
		var result: [WeatherMap.Options] = []
		if let hideScale { result.append(.hideScale(hideScale)) }
		if let controlsLoadDelay { result.append(.controlsLoadDelay(controlsLoadDelay)) }
		if let controlsFadeOnResize { result.append(.controlsFadeOnResize(controlsFadeOnResize)) }
		if let controlsHidden { result.append(.controlsHidden(controlsHidden)) }
		if let forceOverlayPaused { result.append(.forceOverlayPaused(forceOverlayPaused)) }
		if let isUserInteractionEnabled { result.append(.isUserInteractionEnabled(isUserInteractionEnabled)) }
		self = result
	}
}

// GUESS: no preferred size by default.
private struct PreferredMapSizeKey: EnvironmentKey {
	static let defaultValue: CGSize? = nil
}

private struct PerformanceTestConditionsKey: EnvironmentKey {
	static let defaultValue: WeatherMapPerformanceTestConditions? = nil
}

private struct SuspendSnapshotUpdatesKey: EnvironmentKey {
	static let defaultValue: Bool = false
}

private struct MapButtonsKey: EnvironmentKey {
	static let defaultValue: [WeatherMapDisplayMode: [ButtonGroup]] = [:]
}

private struct MapDelegateKey: EnvironmentKey {
	static let defaultValue: (any WeatherMapDelegate)? = nil
}

extension EnvironmentValues {
	public var preferredMapSize: CGSize? {
		get { self[PreferredMapSizeKey.self] }
		set { self[PreferredMapSizeKey.self] = newValue }
	}

	var weatherMapPerformanceTestConditions: WeatherMapPerformanceTestConditions? {
		get { self[PerformanceTestConditionsKey.self] }
		set { self[PerformanceTestConditionsKey.self] = newValue }
	}

	var weatherMapShouldSuspendSnapshotUpdates: Bool {
		get { self[SuspendSnapshotUpdatesKey.self] }
		set { self[SuspendSnapshotUpdatesKey.self] = newValue }
	}

	var weatherMapButtons: [WeatherMapDisplayMode: [ButtonGroup]] {
		get { self[MapButtonsKey.self] }
		set { self[MapButtonsKey.self] = newValue }
	}

	var weatherMapDelegate: (any WeatherMapDelegate)? {
		get { self[MapDelegateKey.self] }
		set { self[MapDelegateKey.self] = newValue }
	}
}

extension View {
	nonisolated public func performanceTestConditions(
		_ conditions: WeatherMapPerformanceTestConditions?
	) -> some View {
		environment(\.weatherMapPerformanceTestConditions, conditions)
	}

	nonisolated public func weatherMapShouldSuspendSnapshotUpdates(
		_ suspended: Bool
	) -> some View {
		environment(\.weatherMapShouldSuspendSnapshotUpdates, suspended)
	}

	nonisolated public func buttons(
		_ displayMode: WeatherMapDisplayMode,
		@ButtonGroupsBuilder buttons: () -> [ButtonGroup]
	) -> some View {
		let groups = buttons()
		return transformEnvironment(\.weatherMapButtons) { existing in
			existing[displayMode] = groups
		}
	}

	nonisolated public func delegate(
		_ delegate: any WeatherMapDelegate
	) -> some View {
		environment(\.weatherMapDelegate, delegate)
	}
}
