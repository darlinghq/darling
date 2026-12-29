// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AVFoundation
@_exported import Cinematic
import CoreMedia
import Foundation

public class CNAssetSpatialAudioInfo {
	private let track: AVAssetTrack

	public init(asset: AVAsset) async throws {
		guard let track = Self.spatialAudioTrack(of: asset) else {
			// QUIRK: domain and code of the refusal. Black-box observation on macOS 26.7.3 (tier 2); test: cinematic_swift.
			throw NSError(domain: "CNCinematicErrorDomain", code: 5, userInfo: [
				NSLocalizedDescriptionKey: "The asset has no spatial audio track that can be read."
			])
		}
		self.track = track
	}

	public class func assetContainsSpatialAudio(asset: AVAsset) async -> Bool {
		spatialAudioTrack(of: asset) != nil
	}

	public var defaultSpatialAudioTrack: AVAssetTrack { track }

	// A stub: Darling cannot separate speech from ambience, so the mix has no parameters and the sound stays as recorded.
	public func audioMix(effectIntensity: Float32, renderingStyle: CNSpatialAudioRenderingStyle) -> AVAudioMix {
		_ = Self.reportUnchangedSound
		return AVAudioMix()
	}

	private static let reportUnchangedSound: Void =
		NSLog("Cinematic: speech and ambience cannot be separated; the audio mix does not change the sound.")

	// A spatial audio recording has a first order ambisonics track (four channels, HOA ACN SN3D), a stereo track
	// for other devices and a metadata track with the mix parameters (WWDC25 session 251).
	// QUIRK: an ambisonic track alone is refused. Black-box observation on macOS 26.7.3 (tier 2); test: cinematic_swift.
	// GUESS: what the metadata track holds is not examined.
	private static func spatialAudioTrack(of asset: AVAsset) -> AVAssetTrack? {
		let audio: [AVAssetTrack] = asset.tracks(withMediaType: .audio) ?? []
		let metadata: [AVAssetTrack] = asset.tracks(withMediaType: .metadata) ?? []
		guard audio.contains(where: { track in formats(of: track).contains { channels(of: $0) == 2 } }),
			!metadata.isEmpty
		else { return nil }
		return audio.first { track in
			formats(of: track).contains { format in
				var size = 0
				let layout = CMAudioFormatDescriptionGetChannelLayout(format, &size)
				return layout?.pointee.mChannelLayoutTag == kAudioChannelLayoutTag_HOA_ACN_SN3D | 4
			}
		}
	}

	private static func formats(of track: AVAssetTrack) -> [CMFormatDescription] {
		track.formatDescriptions.map { $0 as! CMFormatDescription }
	}

	private static func channels(of format: CMFormatDescription) -> UInt32 {
		CMAudioFormatDescriptionGetStreamBasicDescription(format)?.pointee.mChannelsPerFrame ?? 0
	}
}
