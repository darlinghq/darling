// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AVFoundation
import CoreGraphics
@preconcurrency import Foundation

// MARK: - Diagnostics & Audio Processing

// GUESS: constructs Tap-to-Radar diagnostic URLs.
public final class TapToRadarUtilities {
	public enum RadarClassification: Equatable, Hashable, Sendable {
		case crashHangDataLoss
		case otherBug

		internal var queryValue: String {
			switch self {
			case .crashHangDataLoss: return "Crash/Hang/Data Loss"
			case .otherBug: return "Other Bug"
			}
		}
	}

	public struct RadarComponent: Equatable, Hashable, Sendable {
		public let name: String
		public let version: String
		public let id: String

		public init(name: String, version: String, id: String) {
			self.name = name
			self.version = version
			self.id = id
		}

		public static let journaliOS = RadarComponent(name: "Journal", version: "all", id: "0")
	}

	public static func generateTapToRadarURL(
		for component: RadarComponent,
		title: String,
		description: String?,
		classification: RadarClassification,
		attachments: [String]
	) -> URL? {
		var components = URLComponents()
		components.scheme = "tap-to-radar"
		components.host = "new"
		var items: [URLQueryItem] = [
			URLQueryItem(name: "ComponentName", value: component.name),
			URLQueryItem(name: "ComponentVersion", value: component.version),
			URLQueryItem(name: "ComponentID", value: component.id),
			URLQueryItem(name: "Title", value: title),
			URLQueryItem(name: "Classification", value: classification.queryValue),
		]
		if let description {
			items.append(URLQueryItem(name: "Description", value: description))
		}
		if !attachments.isEmpty {
			items.append(URLQueryItem(name: "Attachments", value: attachments.joined(separator: ",")))
		}
		components.queryItems = items
		return components.url
	}
}

// GUESS: diagnostic alert and radar payload.
public struct TTRInfo: Equatable, Hashable, Sendable {
	public let alertTitle: String
	public let alertMessage: String
	public let radarTitle: String
	public let errorDescription: String?
	public let classification: TapToRadarUtilities.RadarClassification

	public init(
		alertTitle: String,
		alertMessage: String,
		radarTitle: String,
		errorDescription: String?,
		classification: TapToRadarUtilities.RadarClassification
	) {
		self.alertTitle = alertTitle
		self.alertMessage = alertMessage
		self.radarTitle = radarTitle
		self.errorDescription = errorDescription
		self.classification = classification
	}
}

// GUESS: computes normalized waveform intensity samples from PCM audio buffers.
public struct AudioIntensityProcessor: Sendable {
	public let outputRate: Double

	public init() {
		self.outputRate = 30.0
	}

	public func process(buffer: AVAudioPCMBuffer) -> ([CGFloat], [CGFloat]) {
		let frameCount = Int(buffer.frameLength)
		let channelCount = Int(buffer.format.channelCount)
		guard frameCount > 0, channelCount > 0, let channelData = buffer.floatChannelData else {
			return ([], [])
		}
		var sumSquares: Double = 0
		var peak: Double = 0
		var validSamples = 0
		if buffer.format.isInterleaved {
			let samples = channelData[0]
			let total = frameCount * channelCount
			for i in 0 ..< total {
				let s = Double(samples[i])
				guard s.isFinite else { continue }
				let absS = abs(s)
				if absS > peak { peak = absS }
				sumSquares += s * s
				validSamples += 1
			}
		} else {
			for ch in 0 ..< channelCount {
				let samples = channelData[ch]
				for i in 0 ..< frameCount {
					let s = Double(samples[i])
					guard s.isFinite else { continue }
					let absS = abs(s)
					if absS > peak { peak = absS }
					sumSquares += s * s
					validSamples += 1
				}
			}
		}
		guard validSamples > 0 else {
			return ([0], [0])
		}
		let rms = CGFloat(min(1.0, sqrt(sumSquares / Double(validSamples))))
		let peakVal = CGFloat(min(1.0, peak))
		return ([rms], [peakVal])
	}

	public func readAudioIntensityLevels(from asset: AVAsset) async throws -> ([CGFloat], [CGFloat]) {
		_ = asset
		return ([], [])
	}
}
