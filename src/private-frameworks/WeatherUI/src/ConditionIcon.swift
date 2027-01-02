// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import UIKit
import WeatherKit

public struct WeatherConditionIcon {
	public let name: String
	// GUESS: colours for the parts of the weather the symbol shows, not necessarily one for each of its layers.
	public let palette: [UIColor]
}

private enum Layer {
	case cloud, sun, moon, rain, snow, bolt, wind, haze, heat, storm

	// GUESS: our own colours, darker where the background is light.
	func color(forLightBackground light: Bool) -> UIColor {
		let colors: (dark: String, light: String)
		switch self {
		case .cloud: colors = ("#FFFFFF", "#8A94A6")
		case .sun: colors = ("#FFD23F", "#E8A200")
		case .moon: colors = ("#E6E9F5", "#5B5F97")
		case .rain: colors = ("#6EC6FF", "#1E78C8")
		case .snow: colors = ("#D6F0FF", "#4A9CC9")
		case .bolt: colors = ("#FFE14D", "#C99700")
		case .wind: colors = ("#CFE3F0", "#5F7D95")
		case .haze: colors = ("#D9C7A7", "#96795A")
		case .heat: colors = ("#FF8A3D", "#D35400")
		case .storm: colors = ("#B8C4D6", "#4B5A73")
		}
		return UIColor(hex: light ? colors.light : colors.dark)
	}
}

extension WeatherCondition {
	// GUESS: which SF Symbol stands for which condition, and its day, night and filled variants.
	public func conditionIcon(isDaylight: Bool, isFilled: Bool, forLightBackground: Bool) -> WeatherConditionIcon {
		let sky = isDaylight ? "sun" : "moon"
		let light: Layer = isDaylight ? .sun : .moon
		let name: String
		let layers: [Layer]
		switch self {
		case .clear, .mostlyClear: (name, layers) = (isDaylight ? "sun.max" : "moon.stars", [light])
		case .partlyCloudy, .mostlyCloudy: (name, layers) = ("cloud.\(sky)", [.cloud, light])
		case .cloudy: (name, layers) = ("cloud", [.cloud])
		case .foggy: (name, layers) = ("cloud.fog", [.cloud, .haze])
		case .haze: (name, layers) = ("\(sky).haze", [light, .haze])
		case .smoky: (name, layers) = ("smoke", [.haze])
		case .blowingDust: (name, layers) = ("\(sky).dust", [light, .haze])
		case .breezy, .windy: (name, layers) = ("wind", [.wind])
		case .drizzle: (name, layers) = ("cloud.drizzle", [.cloud, .rain])
		case .rain: (name, layers) = ("cloud.rain", [.cloud, .rain])
		case .heavyRain: (name, layers) = ("cloud.heavyrain", [.cloud, .rain])
		case .sunShowers: (name, layers) = ("cloud.\(sky).rain", [.cloud, light, .rain])
		case .isolatedThunderstorms, .scatteredThunderstorms: (name, layers) = ("cloud.\(sky).bolt", [.cloud, light, .bolt])
		case .thunderstorms, .strongStorms: (name, layers) = ("cloud.bolt.rain", [.cloud, .bolt, .rain])
		case .hail: (name, layers) = ("cloud.hail", [.cloud, .snow])
		case .sleet, .freezingRain, .freezingDrizzle, .wintryMix: (name, layers) = ("cloud.sleet", [.cloud, .snow])
		case .snow, .heavySnow, .flurries: (name, layers) = ("cloud.snow", [.cloud, .snow])
		case .sunFlurries: (name, layers) = (isDaylight ? "sun.snow" : "cloud.snow", isDaylight ? [.sun, .snow] : [.cloud, .snow])
		case .blowingSnow, .blizzard: (name, layers) = ("wind.snow", [.wind, .snow])
		case .frigid: (name, layers) = ("thermometer.snowflake", [.storm, .snow])
		case .hot: (name, layers) = ("thermometer.sun", [.heat, .sun])
		case .hurricane: (name, layers) = ("hurricane", [.storm])
		case .tropicalStorm: (name, layers) = ("tropicalstorm", [.storm])
		@unknown default: (name, layers) = ("cloud", [.cloud])
		}
		let unfillable = ["wind", "wind.snow", "thermometer.snowflake", "hurricane", "tropicalstorm"]
		return WeatherConditionIcon(
			name: isFilled && !unfillable.contains(name) ? name + ".fill" : name,
			palette: layers.map { $0.color(forLightBackground: forLightBackground) })
	}
}
