// The descriptions are in English only.

public enum WeatherCondition: String, CaseIterable, Codable, CustomStringConvertible, Hashable, Sendable {
	case blizzard
	case blowingDust
	case blowingSnow
	case breezy
	case clear
	case cloudy
	case drizzle
	case flurries
	case foggy
	case freezingDrizzle
	case freezingRain
	case frigid
	case hail
	case haze
	case heavyRain
	case heavySnow
	case hot
	case hurricane
	case isolatedThunderstorms
	case mostlyClear
	case mostlyCloudy
	case partlyCloudy
	case rain
	case scatteredThunderstorms
	case sleet
	case smoky
	case snow
	case strongStorms
	case sunFlurries
	case sunShowers
	case thunderstorms
	case tropicalStorm
	case windy
	case wintryMix

	public var description: String {
		switch self {
		case .blizzard: return "Blizzard"
		case .blowingDust: return "Blowing dust"
		case .blowingSnow: return "Blowing snow"
		case .breezy: return "Breezy"
		case .clear: return "Clear"
		case .cloudy: return "Cloudy"
		case .drizzle: return "Drizzle"
		case .flurries: return "Light snow"
		case .foggy: return "Fog"
		case .freezingDrizzle: return "Freezing drizzle"
		case .freezingRain: return "Freezing rain"
		case .frigid: return "Very cold"
		case .hail: return "Hail"
		case .haze: return "Haze"
		case .heavyRain: return "Heavy rain"
		case .heavySnow: return "Heavy snow"
		case .hot: return "Hot"
		case .hurricane: return "Hurricane"
		case .isolatedThunderstorms: return "Isolated thunderstorms"
		case .mostlyClear: return "Mostly clear"
		case .mostlyCloudy: return "Mostly cloudy"
		case .partlyCloudy: return "Partly cloudy"
		case .rain: return "Rain"
		case .scatteredThunderstorms: return "Scattered thunderstorms"
		case .sleet: return "Sleet"
		case .smoky: return "Smoke"
		case .snow: return "Snow"
		case .strongStorms: return "Strong storms"
		case .sunFlurries: return "Light snow and sun"
		case .sunShowers: return "Rain and sun"
		case .thunderstorms: return "Thunderstorms"
		case .tropicalStorm: return "Tropical storm"
		case .windy: return "Windy"
		case .wintryMix: return "Rain and snow"
		}
	}

	public var accessibilityDescription: String { description }
}

public enum WeatherSeverity: String, CaseIterable, Codable, CustomStringConvertible, Hashable, Sendable {
	case minor
	case moderate
	case severe
	case extreme
	case unknown

	public var description: String {
		switch self {
		case .minor: return "Minor"
		case .moderate: return "Moderate"
		case .severe: return "Severe"
		case .extreme: return "Extreme"
		case .unknown: return "Unknown"
		}
	}

	public var accessibilityDescription: String { description }
}

public enum Precipitation: String, CaseIterable, Codable, CustomStringConvertible, Hashable, Sendable {
	case none
	case hail
	case mixed
	case rain
	case sleet
	case snow

	// Empty for none, as on macOS 26.7.3.
	public var description: String {
		switch self {
		case .none: return ""
		case .hail: return "Hail"
		case .mixed: return "Rain and snow"
		case .rain: return "Rain"
		case .sleet: return "Sleet"
		case .snow: return "Snow"
		}
	}

	public var accessibilityDescription: String { description }
}

public enum PressureTrend: String, CaseIterable, Codable, CustomStringConvertible, Hashable, Sendable {
	case rising
	case falling
	case steady

	public var description: String {
		switch self {
		case .rising: return "Rising"
		case .falling: return "Falling"
		case .steady: return "Steady"
		}
	}

	public var accessibilityDescription: String { description }
}

@frozen public enum MoonPhase: String, CaseIterable, Codable, CustomStringConvertible, Hashable, Sendable {
	case new
	case waxingCrescent
	case firstQuarter
	case waxingGibbous
	case full
	case waningGibbous
	case lastQuarter
	case waningCrescent

	public var description: String {
		switch self {
		case .new: return "New moon"
		case .waxingCrescent: return "Waxing crescent"
		case .firstQuarter: return "First quarter"
		case .waxingGibbous: return "Waxing gibbous"
		case .full: return "Full moon"
		case .waningGibbous: return "Waning gibbous"
		case .lastQuarter: return "Last quarter"
		case .waningCrescent: return "Waning crescent"
		}
	}

	public var accessibilityDescription: String { description }

	public var symbolName: String {
		switch self {
		case .new: return "moonphase.new.moon"
		case .waxingCrescent: return "moonphase.waxing.crescent"
		case .firstQuarter: return "moonphase.first.quarter"
		case .waxingGibbous: return "moonphase.waxing.gibbous"
		case .full: return "moonphase.full.moon"
		case .waningGibbous: return "moonphase.waning.gibbous"
		case .lastQuarter: return "moonphase.last.quarter"
		case .waningCrescent: return "moonphase.waning.crescent"
		}
	}
}
