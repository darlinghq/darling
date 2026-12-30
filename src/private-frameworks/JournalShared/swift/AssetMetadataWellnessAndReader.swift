// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Confetti, reflection, state-of-mind AssetMetadata models and AVAssetReaderSequence
// for JournalShared (Wave 1B). GUESS throughout where inferred from dynamic imports.

import AVFoundation
@preconcurrency import Foundation

// MARK: - Confetti, Reflection & State of Mind Metadata

public struct ConfettiAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let isHost: Bool?
	public let title: AttributedString?
	public let placeName: String?
	public let startDate: Date?
	public let endDate: Date?

	public init(
		isHost: Bool?,
		title: AttributedString?,
		placeName: String?,
		startDate: Date?,
		endDate: Date?
	) {
		self.isHost = isHost
		self.title = title
		self.placeName = placeName
		self.startDate = startDate
		self.endDate = endDate
	}

	private enum CodingKeys: String, CodingKey {
		case isHost
		case title
		case placeName
		case startDate
		case endDate
	}

	public init(from decoder: Decoder) throws {
		let container = try decoder.container(keyedBy: CodingKeys.self)
		self.isHost = try container.decodeIfPresent(Bool.self, forKey: .isHost)
		// GUESS: decode archived NSAttributedString Data first to preserve attributes, with plain String fallback.
		if let archivedData = try? container.decodeIfPresent(Data.self, forKey: .title),
		   let nsAttr = archivedData.getAttributedString() {
			self.title = AttributedString(nsAttr)
		} else if let rawTitle = try container.decodeIfPresent(String.self, forKey: .title) {
			self.title = AttributedString(rawTitle)
		} else {
			self.title = nil
		}
		self.placeName = try container.decodeIfPresent(String.self, forKey: .placeName)
		self.startDate = try container.decodeIfPresent(Date.self, forKey: .startDate)
		self.endDate = try container.decodeIfPresent(Date.self, forKey: .endDate)
	}

	public func encode(to encoder: Encoder) throws {
		var container = encoder.container(keyedBy: CodingKeys.self)
		try container.encodeIfPresent(isHost, forKey: .isHost)
		if let title {
			if let archived = NSAttributedString(title).getAttributedStringAsData() {
				try container.encode(archived, forKey: .title)
			} else {
				try container.encode(String(title.characters), forKey: .title)
			}
		}
		try container.encodeIfPresent(placeName, forKey: .placeName)
		try container.encodeIfPresent(startDate, forKey: .startDate)
		try container.encodeIfPresent(endDate, forKey: .endDate)
	}
}

public struct ReflectionAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let type: Int?
	public let prompt: Data?
	public let colorLight: Data?
	public let colorDark: Data?

	public init(
		type: Int? = nil,
		prompt: Data? = nil,
		colorLight: Data? = nil,
		colorDark: Data? = nil
	) {
		self.type = type
		self.prompt = prompt
		self.colorLight = colorLight
		self.colorDark = colorDark
	}
}

public struct StateOfMindAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let stateOfMindIdentifier: String?
	public let date: Date?
	public let reflectiveInterval: Int?
	public let labels: [Int]?
	public let domains: [Int]?
	public let valenceClassification: Int?
	public let backgroundColorsLight: [Data?]
	public let backgroundColorsDark: [Data?]

	public init(
		stateOfMindIdentifier: String?,
		date: Date?,
		reflectiveInterval: Int?,
		labels: [Int]?,
		domains: [Int]?,
		valenceClassification: Int?,
		backgroundColorsLight: [Data?],
		backgroundColorsDark: [Data?]
	) {
		self.stateOfMindIdentifier = stateOfMindIdentifier
		self.date = date
		self.reflectiveInterval = reflectiveInterval
		self.labels = labels
		self.domains = domains
		self.valenceClassification = valenceClassification
		self.backgroundColorsLight = backgroundColorsLight
		self.backgroundColorsDark = backgroundColorsDark
	}
}

// MARK: - AVAssetReaderSequence

// GUESS: AsyncSequence yielding decoded audio PCM buffers from an AVAsset in `audioFormat`.
public struct AVAssetReaderSequence: AsyncSequence {
	public typealias Element = AVAudioPCMBuffer

	public struct AsyncIterator: AsyncIteratorProtocol {
		private var buffers: [AVAudioPCMBuffer]
		private var index: Int = 0

		internal init(buffers: [AVAudioPCMBuffer]) {
			self.buffers = buffers
		}

		public mutating func next() async throws -> AVAudioPCMBuffer? {
			try Task.checkCancellation()
			guard index < buffers.count else { return nil }
			let item = buffers[index]
			index += 1
			return item
		}
	}

	private let buffers: [AVAudioPCMBuffer]

	public init(asset: AVAsset, audioFormat: AVAudioFormat) async throws {
		try Task.checkCancellation()
		let reader = try AVAssetReader(asset: asset)
		let audioTracks: [AVAssetTrack] = asset.tracks(withMediaType: .audio) ?? []
		guard let track = audioTracks.first else {
			// Still probe local file assets via startReading so missing/unreadable files throw.
			if asset is AVURLAsset {
				if !reader.startReading() {
					throw reader.error ?? NSError(
						domain: "AVFoundationErrorDomain",
						code: -11800,
						userInfo: [NSLocalizedDescriptionKey: "The media could not be opened for reading"]
					)
				}
				reader.cancelReading()
			}
			self.buffers = []
			return
		}

		let outputOpt: AVAssetReaderTrackOutput? = AVAssetReaderTrackOutput(
			track: track,
			outputSettings: audioFormat.settings
		)
		guard let output = outputOpt, reader.canAddOutput(output) else {
			throw NSError(
				domain: "AVFoundationErrorDomain",
				code: -11800,
				userInfo: [NSLocalizedDescriptionKey: "Unable to add audio track output to AVAssetReader"]
			)
		}
		reader.addOutput(output)

		guard reader.startReading() else {
			throw reader.error ?? NSError(
				domain: "AVFoundationErrorDomain",
				code: -11800,
				userInfo: [NSLocalizedDescriptionKey: "AVAssetReader failed to start reading"]
			)
		}

		var collected: [AVAudioPCMBuffer] = []
		while let sampleBuffer = output.copyNextSampleBuffer() {
			if Task.isCancelled {
				reader.cancelReading()
				throw CancellationError()
			}
			if let pcm = Self.decodeLinearPCMBuffer(sampleBuffer, targetFormat: audioFormat) {
				collected.append(pcm)
			}
		}

		if reader.status == .failed {
			throw reader.error ?? NSError(
				domain: "AVFoundationErrorDomain",
				code: -11800,
				userInfo: [NSLocalizedDescriptionKey: "AVAssetReader failed while reading audio"]
			)
		}
		if reader.status == .cancelled {
			throw CancellationError()
		}
		self.buffers = collected
	}

	public func makeAsyncIterator() -> AsyncIterator {
		AsyncIterator(buffers: buffers)
	}

	private static func decodeLinearPCMBuffer(
		_ sampleBuffer: CMSampleBuffer,
		targetFormat: AVAudioFormat
	) -> AVAudioPCMBuffer? {
		guard let blockBuffer = CMSampleBufferGetDataBuffer(sampleBuffer) else {
			return nil
		}
		let byteCount = CMBlockBufferGetDataLength(blockBuffer)
		guard byteCount > 0 else { return nil }

		var rawBytes = [UInt8](repeating: 0, count: byteCount)
		let copyStatus = rawBytes.withUnsafeMutableBytes { dst -> OSStatus in
			guard let base = dst.baseAddress else { return OSStatus(kCMBlockBufferBadPointerParameterErr) }
			return CMBlockBufferCopyDataBytes(blockBuffer, 0, byteCount, base)
		}
		guard copyStatus == kCMBlockBufferNoErr else { return nil }

		let sourceASBD: AudioStreamBasicDescription
		if let fmtDesc = CMSampleBufferGetFormatDescription(sampleBuffer),
		   let asbdPtr = CMAudioFormatDescriptionGetStreamBasicDescription(fmtDesc) {
			sourceASBD = asbdPtr.pointee
		} else {
			sourceASBD = targetFormat.streamDescription.pointee
		}
		guard sourceASBD.mFormatID == kAudioFormatLinearPCM else { return nil }

		let srcChannels = Swift.max(1, Int(sourceASBD.mChannelsPerFrame))
		let bitsPerChannel = Int(sourceASBD.mBitsPerChannel)
		guard bitsPerChannel == 16 || bitsPerChannel == 32 || bitsPerChannel == 64 else { return nil }
		let bytesPerSample = bitsPerChannel / 8
		let isFloat = (sourceASBD.mFormatFlags & kAudioFormatFlagIsFloat) != 0
		let isNonInterleaved = (sourceASBD.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0
		let isBigEndian = (sourceASBD.mFormatFlags & kAudioFormatFlagIsBigEndian) != 0

		let bytesPerFrame = isNonInterleaved ? bytesPerSample : (bytesPerSample * srcChannels)
		let totalPerChannelBytes = isNonInterleaved ? (byteCount / srcChannels) : byteCount
		guard bytesPerFrame > 0, totalPerChannelBytes >= bytesPerFrame else { return nil }
		let frameCount = totalPerChannelBytes / bytesPerFrame
		guard frameCount > 0, frameCount <= Int(AVAudioFrameCount.max) else { return nil }

		let dstChannels = Swift.max(1, Int(targetFormat.channelCount))
		guard let pcmBuffer = AVAudioPCMBuffer(pcmFormat: targetFormat, frameCapacity: AVAudioFrameCount(frameCount)) else {
			return nil
		}
		pcmBuffer.frameLength = AVAudioFrameCount(frameCount)

		func readSample(frame: Int, channel: Int) -> Float {
			let srcCh = Swift.min(channel, srcChannels - 1)
			let offset: Int
			if isNonInterleaved {
				offset = srcCh * (frameCount * bytesPerSample) + frame * bytesPerSample
			} else {
				offset = frame * bytesPerFrame + srcCh * bytesPerSample
			}
			guard offset + bytesPerSample <= rawBytes.count else { return 0 }
			if bitsPerChannel == 16 && !isFloat {
				let u: UInt16 = isBigEndian
					? (UInt16(rawBytes[offset]) << 8) | UInt16(rawBytes[offset + 1])
					: UInt16(rawBytes[offset]) | (UInt16(rawBytes[offset + 1]) << 8)
				return Float(Int16(bitPattern: u)) / 32768.0
			} else if bitsPerChannel == 32 {
				let u: UInt32 = isBigEndian
					? (UInt32(rawBytes[offset]) << 24) | (UInt32(rawBytes[offset + 1]) << 16)
						| (UInt32(rawBytes[offset + 2]) << 8) | UInt32(rawBytes[offset + 3])
					: UInt32(rawBytes[offset]) | (UInt32(rawBytes[offset + 1]) << 8)
						| (UInt32(rawBytes[offset + 2]) << 16) | (UInt32(rawBytes[offset + 3]) << 24)
				return isFloat ? Float(bitPattern: u) : Float(Int32(bitPattern: u)) / 2_147_483_648.0
			} else if bitsPerChannel == 64 && isFloat {
				var u: UInt64 = 0
				for i in 0..<8 {
					let shift = isBigEndian ? ((7 - i) * 8) : (i * 8)
					u |= UInt64(rawBytes[offset + i]) << shift
				}
				return Float(Double(bitPattern: u))
			}
			return 0
		}

		let stride = Swift.max(1, Int(pcmBuffer.stride))
		if let floatData = pcmBuffer.floatChannelData {
			for ch in 0..<dstChannels {
				let dst = floatData[ch]
				for f in 0..<frameCount {
					dst[f * stride] = readSample(frame: f, channel: ch)
				}
			}
		} else if let int16Data = pcmBuffer.int16ChannelData {
			for ch in 0..<dstChannels {
				let dst = int16Data[ch]
				for f in 0..<frameCount {
					let raw = readSample(frame: f, channel: ch)
					let finite = raw.isFinite ? raw : 0
					let clamped = Swift.max(-1.0, Swift.min(1.0, finite))
					dst[f * stride] = Int16(Swift.max(-32768.0, Swift.min(32767.0, clamped * 32767.0)))
				}
			}
		} else if let int32Data = pcmBuffer.int32ChannelData {
			for ch in 0..<dstChannels {
				let dst = int32Data[ch]
				for f in 0..<frameCount {
					let raw = readSample(frame: f, channel: ch)
					let finite = raw.isFinite ? Double(raw) : 0.0
					let clamped = Swift.max(-1.0, Swift.min(1.0, finite))
					dst[f * stride] = Int32(Swift.max(-2_147_483_648.0, Swift.min(2_147_483_647.0, clamped * 2_147_483_647.0)))
				}
			}
		} else {
			return nil
		}
		return pcmBuffer
	}
}
