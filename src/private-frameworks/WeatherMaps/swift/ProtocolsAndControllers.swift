// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import UIKit
import WeatherCore

public enum WeatherMapPreviewLocationState: Equatable, Sendable {
	case loading
	case loaded(location: WeatherCore.Location)
}

// GUESS: class-bound. Neither the imported names nor a .tbd file say.
public protocol WeatherMapPreviewProviderType: AnyObject {
	var locationState: WeatherMapPreviewLocationState { get set }
}

// GUESS: class-bound. Neither the imported names nor a .tbd file say.
public protocol WeatherMapZoomControllerDelegate: AnyObject {
	func didRequestZoomIn(_ controller: WeatherMapZoomControllerType)
	func didRequestZoomOut(_ controller: WeatherMapZoomControllerType)
	func didRequestZoomReset(_ controller: WeatherMapZoomControllerType)
	func didRequestCurrentZoomLevel(_ controller: WeatherMapZoomControllerType) -> CGFloat?
	func didRequestStopLinearZoom(_ controller: WeatherMapZoomControllerType)
	func didRequestStartLinearZoomIn(_ controller: WeatherMapZoomControllerType)
	func didRequestStartLinearZoomOut(_ controller: WeatherMapZoomControllerType)
	func didRequestGoToCurrentLocation(_ controller: WeatherMapZoomControllerType)
}

// GUESS: class-bound. Neither the imported names nor a .tbd file say.
public protocol WeatherMapZoomControllerType: AnyObject {
	var delegate: WeatherMapZoomControllerDelegate? { get set }
	var currentZoomLevel: CGFloat? { get }
	func stopLinearZoom()
	func startLinearZoomIn()
	func startLinearZoomOut()
	func resetZoom()
	func goToCurrentLocation()
	func zoomIn()
	func zoomOut()
}

// GUESS: not class-bound. Neither the imported names nor a .tbd file say.
public protocol WeatherMapOverlayMetaDataRefresherType {
	func refreshMetadata(purpose: WeatherMapPurpose)
}

// GUESS: not class-bound. The imported names give only Equatable.
public protocol WeatherMapDelegate: Equatable {
	func handleEvent(_ event: WeatherMap.Event)
	func canAddLocation(_ location: WeatherCore.Location) -> Bool
	func canViewLocation(_ location: WeatherCore.Location) -> Bool
	func handleLocationAction(_ action: WeatherMap.LocationAction)
	func provideZoomController() -> WeatherMapZoomControllerType?
	func providePreviewViewController() -> (UIViewController & WeatherMapPreviewProviderType)?
}

// GUESS: the defaults allow nothing, offer nothing and ignore actions.
extension WeatherMapDelegate {
	public func canAddLocation(_ location: WeatherCore.Location) -> Bool {
		false
	}

	public func canViewLocation(_ location: WeatherCore.Location) -> Bool {
		false
	}

	public func handleLocationAction(_ action: WeatherMap.LocationAction) {}

	public func provideZoomController() -> WeatherMapZoomControllerType? {
		nil
	}

	public func providePreviewViewController() -> (UIViewController & WeatherMapPreviewProviderType)? {
		nil
	}
}
