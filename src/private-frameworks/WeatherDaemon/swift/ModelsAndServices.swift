// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Core WeatherDaemon models, errors, service protocols, and assembly types.
// GUESS throughout where inferred solely from dynamic import tables.

import CoreLocation
@preconcurrency import Foundation
import TeaFoundation

// MARK: - Weather Condition & Product Models

public enum ConditionCode: Equatable, Hashable, Sendable {
	case clear
	case cloudy
	case mostlyCloudy
	case partlyCloudy
	case rain
	case snow
	case strongStorms
	case thunderstorms
}

public enum WeatherProduct: Equatable, Hashable, Sendable {
	case currentWeather
	case forecastDaily
	case forecastHourly
}

public enum WeatherModel {
	public struct MissingProductError: Error, Equatable, Hashable, Sendable {
		public let product: WeatherProduct

		public init(product: WeatherProduct) {
			self.product = product
		}
	}
}

// GUESS: minimal cases for metadata provenance.
public enum SourceType: String, Equatable, Hashable, Sendable, Encodable {
	case apple
	case thirdParty
	case unknown
}

// GUESS: minimal cases for precipitation classification.
public enum PrecipitationType: String, Equatable, Hashable, Sendable, Encodable {
	case none
	case rain
	case snow
	case sleet
	case hail
	case mixed
}

public struct ForecastSummary: Equatable, Hashable, Sendable {
	// GUESS: minimal intensity levels for precipitation/weather summaries.
	public enum Intensity: String, Equatable, Hashable, Sendable, Encodable {
		case light
		case moderate
		case heavy
	}
}

public struct Metadata: Equatable, Hashable, Sendable, Encodable {
	// GUESS: standard unit systems.
	public enum Units: String, Equatable, Hashable, Sendable, Encodable {
		case metric
		case imperial
	}

	public let readTime: Date
	public let expireTime: Date
	public let reportedTime: Date?
	public let version: Int?
	public let latitude: Double
	public let longitude: Double
	public let language: String?
	public let providerName: String?
	public let providerLogo: String?
	public let temporarilyUnavailable: Bool?
	public let units: Units?
	public let attributionUrl: String?
	public let sourceType: SourceType?

	public init(
		readTime: Date,
		expireTime: Date,
		reportedTime: Date?,
		version: Int?,
		latitude: Double,
		longitude: Double,
		language: String?,
		providerName: String?,
		providerLogo: String?,
		temporarilyUnavailable: Bool?,
		units: Units?,
		attributionUrl: String?,
		sourceType: SourceType?
	) {
		self.readTime = readTime
		self.expireTime = expireTime
		self.reportedTime = reportedTime
		self.version = version
		self.latitude = latitude
		self.longitude = longitude
		self.language = language
		self.providerName = providerName
		self.providerLogo = providerLogo
		self.temporarilyUnavailable = temporarilyUnavailable
		self.units = units
		self.attributionUrl = attributionUrl
		self.sourceType = sourceType
	}
}

// GUESS: minimal encodable container for next-hour forecast payload.
public struct NextHourForecast: Equatable, Hashable, Sendable, Encodable {
	public let metadata: Metadata?

	public init(metadata: Metadata? = nil) {
		self.metadata = metadata
	}
}

public struct LocationInfo: Equatable, Hashable, Sendable {
	public let metadata: Metadata
	public let primaryName: String
	public let secondaryName: String?
	public let preciseName: String?
	public let countryCode: String?
	public let timeZone: String

	public init(
		metadata: Metadata,
		primaryName: String,
		secondaryName: String?,
		preciseName: String?,
		countryCode: String?,
		timeZone: String
	) {
		self.metadata = metadata
		self.primaryName = primaryName
		self.secondaryName = secondaryName
		self.preciseName = preciseName
		self.countryCode = countryCode
		self.timeZone = timeZone
	}
}

public struct LocationInfoResult: Equatable, Hashable, Sendable {
	public let locationInfo: LocationInfo
	public let isExact: Bool

	public init(locationInfo: LocationInfo, isExact: Bool) {
		self.locationInfo = locationInfo
		self.isExact = isExact
	}
}

public struct WeatherRequestLocationOptions: Equatable, Hashable, Sendable {
	public let decimalPrecision: Int?

	public init(decimalPrecision: Int? = nil) {
		self.decimalPrecision = decimalPrecision
	}
}

public struct WeatherDataRequestOptions: Equatable, Hashable, Sendable {
	public let locationOptions: WeatherRequestLocationOptions?
	public let treatmentIdentifiers: [Int64]
	public let timeZone: TimeZone?

	public init(
		locationOptions: WeatherRequestLocationOptions? = nil,
		treatmentIdentifiers: [Int64] = [],
		timeZone: TimeZone? = nil
	) {
		self.locationOptions = locationOptions
		self.treatmentIdentifiers = treatmentIdentifiers
		self.timeZone = timeZone
	}
}

// MARK: - Networking, Errors & Authentication

public struct WDSEndpoint {
	public let url: URL
	public let portOverrideProvider: (() -> Int)?

	public init(url: URL, portOverrideProvider: (() -> Int)?) {
		self.url = url
		self.portOverrideProvider = portOverrideProvider
	}
}

public enum WDSClientErrors: Error {
	case networkError(Error)
	case responseFailed(HTTPURLResponse, String?)
	case missingResponse
	case invalidAuthorization(HTTPURLResponse)
	case unexpectedDateFormat
	case failedToCreateResponseModel(Error?)
}

public final class WDSJWTAuthenticatorService {
	public enum Errors: Error {
		case invalidJWTResponse(HTTPURLResponse?)
		case invalidServerResponse
		case invalidBundleIdentifier(String?)
		case failedToGenerateSigningRequestData
	}

	public init() {}
}

// GUESS: protocol requirements limited to descriptors imported by clients.
public protocol DaemonConfigurationProviderType {}

public protocol NetworkMonitorType {}

public protocol WDSAuthenticatorType {}

public protocol WDSAuthenticatorFactoryType {
	func makeAuthenticator(for endpoint: WDSEndpoint) -> WDSAuthenticatorType
}

private final class DefaultWDSAuthenticator: WDSAuthenticatorType {
	let endpoint: WDSEndpoint

	init(endpoint: WDSEndpoint) {
		self.endpoint = endpoint
	}
}

public final class WDSAuthenticatorFactory: WDSAuthenticatorFactoryType {
	private let clientConfigurationProvider: DaemonConfigurationProviderType

	public init(clientConfigurationProvider: DaemonConfigurationProviderType) {
		self.clientConfigurationProvider = clientConfigurationProvider
	}

	public func makeAuthenticator(for endpoint: WDSEndpoint) -> WDSAuthenticatorType {
		DefaultWDSAuthenticator(endpoint: endpoint)
	}
}

public protocol GeocodeWeatherServiceType {
	func resolveLocationInfo(options: WeatherDataRequestOptions, location: CLLocation) -> Promise<LocationInfo>
	func resolveLocationInfoResult(options: WeatherDataRequestOptions, location: CLLocation) -> Promise<LocationInfoResult>
	func shouldFetchFromGeoServicesAfterError(_ error: Error) -> Bool
}

// MARK: - Actor, Demo Provider, Data Stores & Assembly

public struct NotificationsActor {
	public actor Actor {
		public init() {}
	}

	public static let shared = Actor()
}

public final class DemoDataProvider {
	public init() {}

	// GUESS: resolves demo fixture data from the framework or main bundle.
	public func demoData(named name: String, subdirectory: String?) -> Data? {
		guard !name.isEmpty,
		      name != ".",
		      name != "..",
		      !name.contains("/"),
		      !name.contains("\0") else {
			return nil
		}
		if let subdirectory {
			guard !subdirectory.hasPrefix("/"),
			      !subdirectory.contains("\0"),
			      !subdirectory.split(separator: "/").contains("..") else {
				return nil
			}
		}
		let nsName = name as NSString
		let baseName = nsName.deletingPathExtension
		let ext = nsName.pathExtension
		var bundles: [Bundle] = []
		let frameworkBundle: Bundle? = Bundle(for: DemoDataProvider.self)
		if let frameworkBundle {
			bundles.append(frameworkBundle)
		}
		bundles.append(Bundle.main)
		for bundle in bundles {
			if let url = bundle.url(forResource: name, withExtension: nil, subdirectory: subdirectory),
			   let data = try? Data(contentsOf: url) {
				return data
			}
			if !ext.isEmpty,
			   let url = bundle.url(forResource: baseName, withExtension: ext, subdirectory: subdirectory),
			   let data = try? Data(contentsOf: url) {
				return data
			}
		}
		return nil
	}
}

// GUESS: Wave 1 store shells; TeaDB-backed location property deferred until TeaDB lands.
public final class WeatherDataStore {
	public init() {}
}

public final class WeatherStatisticsDataStore {
	public init() {}
}

public final class Assembly: BundleAssemblyType {
	public init() {}
}
