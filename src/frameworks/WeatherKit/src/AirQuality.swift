@preconcurrency import Foundation

// Not documented. The names are those that applications import.
public struct AirQualityScaleCategory: Codable, Equatable, Sendable {
	public let description: String
	public let color: String
}

public struct AirQualityScale: Codable, Equatable, Sendable {
	public let isNumerical: Bool
}

public struct AirQuality: Codable, Equatable, Sendable {
	public let index: Int
	public let scale: AirQualityScale
	public let currentScaleCategory: AirQualityScaleCategory
	public let learnMoreURL: URL
	public let metadata: WeatherMetadata
}
