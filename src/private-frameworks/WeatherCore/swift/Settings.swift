// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// TeaSettings.Domain and TeaSettings.Settings extensions for WeatherCore (Wave 1A).
// GUESS throughout where inferred from dynamic imports.

@preconcurrency import Foundation
import TeaSettings

public extension TeaSettings.Domain {
	static let weatherInternal = Domain.domain("com.apple.weather.internal")
}

public extension TeaSettings.Settings {
	struct WeatherEnvironment {
		public static let apsEnvironment = Setting<APSEnvironment>(
			"weather.environment.aps", defaultValue: .production, domain: .weatherInternal, access: .public)
		public static let contentEnvironment = Setting<ContentEnvironment>(
			"weather.environment.content", defaultValue: .production, domain: .weatherInternal, access: .public)
		public static let localServerURL = Setting<String>(
			"weather.environment.localServerURL", defaultValue: "", domain: .weatherInternal, access: .public)
		public static let localServerPort = Setting<Int>(
			"weather.environment.localServerPort", defaultValue: 0, domain: .weatherInternal, access: .public)
	}

	struct WeatherMenu {
		public static let forceEnableEvents = Setting<Bool>(
			"weather.menu.forceEnableEvents", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let enableCacheObservation = Setting<Bool>(
			"weather.menu.enableCacheObservation", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let forceFirstLaunchOfTheDay = Setting<Bool>(
			"weather.menu.forceFirstLaunchOfTheDay", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let forceAllowLaunchEventForNonDnuUsers = Setting<Bool>(
			"weather.menu.forceAllowLaunchEventForNonDnuUsers", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let demoMode = Setting<Bool>(
			"weather.menu.demoMode", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct ActiveUser {
		public static let resetActiveUserStatusOnNextLaunch = Setting<Bool>(
			"weather.activeUser.resetStatusOnNextLaunch", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct HomeAndWork {
		public static let showHomeAndWorkLabels = Setting<Bool>(
			"weather.homeAndWork.showLabels", defaultValue: true, domain: .weatherInternal, access: .public)

		public static var homeAndWorkLabelEnabled: Bool {
			SettingReader.shared.read(showHomeAndWorkLabels)
		}
	}

	struct Notifications {
		public struct Precipitation {
			public final class Overrides {
				public enum Conditions: String, CaseIterable, Settable, Sendable {
					case none, clear, rain, snow, sleet, hail
				}

				public enum Location: String, CaseIterable, Settable, Sendable {
					case none, current, saved
				}

				public enum EventDate: String, CaseIterable, Settable, Sendable {
					case none, now, soon, later
				}

				public enum Intensity: String, CaseIterable, Settable, Sendable {
					case none, light, moderate, heavy
				}

				public static let nextCondition = Setting<Conditions>(
					"weather.notifications.precipitation.overrides.nextCondition", defaultValue: .none, domain: .weatherInternal, access: .public)
				public static let currentCondition = Setting<Conditions>(
					"weather.notifications.precipitation.overrides.currentCondition", defaultValue: .none, domain: .weatherInternal, access: .public)
				public static let date = Setting<EventDate>(
					"weather.notifications.precipitation.overrides.date", defaultValue: .none, domain: .weatherInternal, access: .public)
				public static let location = Setting<Location>(
					"weather.notifications.precipitation.overrides.location", defaultValue: .none, domain: .weatherInternal, access: .public)
				public static let intensity = Setting<Intensity>(
					"weather.notifications.precipitation.overrides.intensity", defaultValue: .none, domain: .weatherInternal, access: .public)

				public init() {}
			}

			public static let evaluate = Setting<Bool>(
				"weather.notifications.precipitation.evaluate", defaultValue: true, domain: .weatherInternal, access: .public)
			public static let overrides = Overrides()
		}

		public struct Severe {
			public static let debugNotifications = Setting<Bool>(
				"weather.notifications.severe.debug", defaultValue: false, domain: .weatherInternal, access: .public)
			public static let filterHandledAlerts = Setting<Bool>(
				"weather.notifications.severe.filterHandledAlerts", defaultValue: true, domain: .weatherInternal, access: .public)
			public static let useGlobalChannelMap = Setting<Bool>(
				"weather.notifications.severe.useGlobalChannelMap", defaultValue: false, domain: .weatherInternal, access: .public)
			public static let simulateAlertUpdates = Setting<Bool>(
				"weather.notifications.severe.simulateAlertUpdates", defaultValue: false, domain: .weatherInternal, access: .public)
		}
	}

	struct SavedLocations {
		public static let forceMigrateToCoherence = Setting<Bool>(
			"weather.savedLocations.forceMigrateToCoherence", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let removeCoherenceContainer = Setting<Bool>(
			"weather.savedLocations.removeCoherenceContainer", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct LocationsOfInterest {
		public static let mockedHomeAndWorkLocation = Setting<MockHomeAndWorkLocation>(
			"weather.loi.mockedHomeAndWorkLocation", defaultValue: .none, domain: .weatherInternal, access: .public)
	}

	struct LocationIntelligence {
		public static let useSignificantLocationsEnabled = Setting<Bool>(
			"weather.locationIntelligence.useSignificantLocationsEnabled", defaultValue: false, domain: .weatherInternal, access: .public)

		public struct Debug {
			public struct Notifications {
				public static let debugSendPredictedLocationNotificationAfterTogglingFeature = Setting<Bool>(
					"weather.locIntel.debug.notifications.sendAfterToggle", defaultValue: false, domain: .weatherInternal, access: .public)
				public static let filterCloudChannelWeatherAlertsByTier = Setting<Bool>(
					"weather.locIntel.debug.notifications.filterByTier", defaultValue: true, domain: .weatherInternal, access: .public)
				public static let filterCloudChannelWeatherAlertsByPredictedTimeWindow = Setting<Bool>(
					"weather.locIntel.debug.notifications.filterByTimeWindow", defaultValue: true, domain: .weatherInternal, access: .public)
				public static let refreshInterval = Setting<Int>(
					"weather.locIntel.debug.notifications.refreshInterval", defaultValue: 3600, domain: .weatherInternal, access: .public)
				public static let enableLocIntelOverrides = Setting<Bool>(
					"weather.locIntel.debug.notifications.enableOverrides", defaultValue: false, domain: .weatherInternal, access: .public)
				public static let minProbabilityThreshold = Setting<Double>(
					"weather.locIntel.debug.notifications.minProbabilityThreshold", defaultValue: 0.5, domain: .weatherInternal, access: .public)
			}

			public struct IntentDonations {
				public static let refreshInterval = Setting<Int>(
					"weather.locIntel.debug.intentDonations.refreshInterval", defaultValue: 3600, domain: .weatherInternal, access: .public)
				public static let enableLocIntelOverrides = Setting<Bool>(
					"weather.locIntel.debug.intentDonations.enableOverrides", defaultValue: false, domain: .weatherInternal, access: .public)
				public static let minProbabilityThreshold = Setting<Double>(
					"weather.locIntel.debug.intentDonations.minProbabilityThreshold", defaultValue: 0.5, domain: .weatherInternal, access: .public)
			}

			public static let forceEnableLocationIntelligenceFeature = Setting<Bool>(
				"weather.locIntel.debug.forceEnable", defaultValue: false, domain: .weatherInternal, access: .public)
			public static let mockPredictedLocationCoordinates = Setting<String>(
				"weather.locIntel.debug.mockCoordinates", defaultValue: "", domain: .weatherInternal, access: .public)
			public static let mockWeatherAlertCount = Setting<Int>(
				"weather.locIntel.debug.mockWeatherAlertCount", defaultValue: 0, domain: .weatherInternal, access: .public)
			public static let useMockedWeatherAlert = Setting<Bool>(
				"weather.locIntel.debug.useMockedWeatherAlert", defaultValue: false, domain: .weatherInternal, access: .public)
			public static let useMockedPredictedLocations = Setting<Bool>(
				"weather.locIntel.debug.useMockedPredictedLocations", defaultValue: false, domain: .weatherInternal, access: .public)
		}
	}

	struct InternationalAuthenticity {
		public static let verticalHeroForceInAllLocales = Setting<FeatureState>(
			"weather.intlAuth.verticalHeroForceInAllLocales", defaultValue: .default, domain: .weatherInternal, access: .public)

		public static var verticalHeroEnabledForCurrentLocale: Bool {
			SettingReader.shared.isEnabled(verticalHeroForceInAllLocales, with: Locale.current.language.isChinese)
		}
	}

	enum Beaufort {
		public static let forceEnabled = Setting<Bool>(
			"weather.beaufort.forceEnabled", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct Features {
		public static let locationIntelligence = Setting<FeatureState>(
			"weather.features.locationIntelligence", defaultValue: .default, domain: .weatherInternal, access: .public)
		public static let useOutageMitigationBanner = Setting<Bool>(
			"weather.features.useOutageMitigationBanner", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct Identity {
		public static let resetReportWeatherUserIdentifierOnNextLaunch = Setting<Bool>(
			"weather.identity.resetReportWeatherIdentifier", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let resetAllOnNextLaunch = Setting<Bool>(
			"weather.identity.resetAll", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let resetUserIdentifierOnNextLaunch = Setting<Bool>(
			"weather.identity.resetUserIdentifier", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let resetPrivateUserIdentifierOnNextLaunch = Setting<Bool>(
			"weather.identity.resetPrivateUserIdentifier", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct Location {
		public final class ForceDefaultLocations {
			public static let defaultLocationsCountryOverride = Setting<String>(
				"weather.location.forceDefault.countryOverride", defaultValue: "", domain: .weatherInternal, access: .public)
			public static let defaultLocationsTimeZoneOverride = Setting<String>(
				"weather.location.forceDefault.timeZoneOverride", defaultValue: "", domain: .weatherInternal, access: .public)

			public init() {}
		}

		public static let mockedCurrentLocation = Setting<MockLocation>(
			"weather.location.mockedCurrentLocation", defaultValue: .none, domain: .weatherInternal, access: .public)
		public static let forceDefaultLocations = ForceDefaultLocations()
		public static let useThoth = Setting<Bool>(
			"weather.location.useThoth", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct StubData {
		public static let singleCity = Setting<Bool>(
			"weather.stubData.singleCity", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let includeNextHourPrecipitation = Setting<Bool>(
			"weather.stubData.includeNextHourPrecipitation", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct AppConfig {
		public static let clearConfigCacheOnNextLaunch = Setting<Bool>(
			"weather.appConfig.clearCacheOnNextLaunch", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let forceDefault = Setting<Bool>(
			"weather.appConfig.forceDefault", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let disableNetworkTelemetry = Setting<Bool>(
			"weather.appConfig.disableNetworkTelemetry", defaultValue: false, domain: .weatherInternal, access: .public)
	}

	struct Geocoding {
		public enum ClientServerSideRevGeocode: String, CaseIterable, Settable, Sendable {
			case `default`, client, server
		}

		public static let bypassGreenTea = Setting<Bool>(
			"weather.geocoding.bypassGreenTea", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let clearReverseGeocodingCacheOnNextLaunch = Setting<Bool>(
			"weather.geocoding.clearReverseCache", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let bypassReverseGeocodingCache = Setting<Bool>(
			"weather.geocoding.bypassReverseCache", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let useBackgroundReverseGeocodingPriority = Setting<Bool>(
			"weather.geocoding.useBackgroundPriority", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let clearGeocodingCacheOnNextLaunch = Setting<Bool>(
			"weather.geocoding.clearCache", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let bypassGeocodingCache = Setting<Bool>(
			"weather.geocoding.bypassCache", defaultValue: false, domain: .weatherInternal, access: .public)
		public static let clientServerSideRevGeo = Setting<ClientServerSideRevGeocode>(
			"weather.geocoding.clientServerSideRevGeo", defaultValue: .default, domain: .weatherInternal, access: .public)
		public static let clearCurrentLocationCacheOnNextLaunch = Setting<Bool>(
			"weather.geocoding.clearCurrentLocationCache", defaultValue: false, domain: .weatherInternal, access: .public)
	}
}
