// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// CNAssetSpatialAudioInfo: an asset without spatial audio is refused, and a missing file does not crash.
// The public part uses only public API, so it also runs against Apple's Cinematic.

import AVFoundation
import Cinematic
import CoreMedia
import Foundation

private func fail(_ message: String) -> Never {
	fputs("FAIL: \(message)\n", stderr)
	exit(1)
}

// A short stereo recording of silence: 16-bit PCM in a WAV file.
private func writeStereoWave(to url: URL) {
	var data = Data()
	func text(_ s: String) { data.append(contentsOf: Array(s.utf8)) }
	func number(_ v: UInt32, _ bytes: Int) { for i in 0..<bytes { data.append(UInt8(truncatingIfNeeded: v >> (8 * i))) } }
	let size: UInt32 = 4800 * 4
	text("RIFF"); number(36 + size, 4); text("WAVE")
	text("fmt "); number(16, 4); number(1, 2); number(2, 2); number(48000, 4); number(192000, 4); number(4, 2); number(16, 2)
	text("data"); number(size, 4)
	data.append(Data(count: Int(size)))
	do { try data.write(to: url) } catch { fail("cannot write \(url.path): \(error)") }
}

// Silence in the four channels of first order ambisonics, as 16-bit PCM in a CAF file with a channel layout.
private func writeAmbisonicCaf(to url: URL) {
	var data = Data()
	func text(_ s: String) { data.append(contentsOf: Array(s.utf8)) }
	func number(_ v: UInt64, _ bytes: Int) { for i in (0..<bytes).reversed() { data.append(UInt8(truncatingIfNeeded: v >> (8 * i))) } }
	let size = 4800 * 8
	text("caff"); number(1, 2); number(0, 2)
	text("desc"); number(32, 8); number(Double(48000).bitPattern, 8); text("lpcm")
	number(2, 4); number(8, 4); number(1, 4); number(4, 4); number(16, 4)
	text("chan"); number(12, 8); number(UInt64(kAudioChannelLayoutTag_HOA_ACN_SN3D | 4), 4); number(0, 4); number(0, 4)
	text("data"); number(UInt64(4 + size), 8); number(0, 4)
	data.append(Data(count: size))
	do { try data.write(to: url) } catch { fail("cannot write \(url.path): \(error)") }
}

private func expectRefused(_ asset: AVAsset, _ what: String) async {
	if await CNAssetSpatialAudioInfo.assetContainsSpatialAudio(asset: asset) {
		fail("\(what) is reported as spatial audio")
	}
	do {
		_ = try await CNAssetSpatialAudioInfo(asset: asset)
		fail("init accepts \(what)")
	} catch {
		let refusal = error as NSError
		if refusal.domain != "CNCinematicErrorDomain" || refusal.code != 5 {
			fail("the error for \(what) is \(refusal.domain) \(refusal.code)")
		}
	}
}

#if DARLING
// Darling's demuxer gives file tracks no channel layout, so the tracks are built here.
private final class LayoutTrack: AVAssetTrack {
	var descriptions: [Any] = []
	override var formatDescriptions: [Any] { descriptions }
}

private final class LayoutAsset: AVAsset {
	var audio: [AVAssetTrack] = []
	var timed: [AVAssetTrack] = []
	override func tracks(withMediaType mediaType: AVMediaType) -> [AVAssetTrack] {
		mediaType == .audio ? audio : mediaType == .metadata ? timed : []
	}
}

private func track(tag: AudioChannelLayoutTag, channels: UInt32) -> AVAssetTrack {
	var format = AudioStreamBasicDescription(mSampleRate: 48000, mFormatID: AudioFormatID(kAudioFormatLinearPCM),
		mFormatFlags: AudioFormatFlags(kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked), mBytesPerPacket: 4 * channels,
		mFramesPerPacket: 1, mBytesPerFrame: 4 * channels, mChannelsPerFrame: channels, mBitsPerChannel: 32,
		mReserved: 0)
	var layout = AudioChannelLayout()
	layout.mChannelLayoutTag = tag
	var description: CMAudioFormatDescription?
	let status = CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &format, MemoryLayout<AudioChannelLayout>.size,
		&layout, 0, nil, nil, &description)
	guard status == 0, let description else { fail("CMAudioFormatDescriptionCreate: \(status)") }
	let result = LayoutTrack()
	result.descriptions = [description]
	return result
}

private func spatialLayouts() async {
	let stereo = track(tag: kAudioChannelLayoutTag_Stereo, channels: 2)
	let ambisonic = track(tag: kAudioChannelLayoutTag_HOA_ACN_SN3D | 4, channels: 4)
	let asset = LayoutAsset()
	asset.timed = [AVAssetTrack()]
	asset.audio = [stereo, track(tag: kAudioChannelLayoutTag_Quadraphonic, channels: 4)]
	await expectRefused(asset, "an asset with stereo and quadraphonic tracks")
	asset.audio = [ambisonic]
	await expectRefused(asset, "an asset without a stereo track")
	asset.audio = [stereo, ambisonic]
	asset.timed = []
	await expectRefused(asset, "an asset without a metadata track")
	asset.timed = [AVAssetTrack()]

	if !(await CNAssetSpatialAudioInfo.assetContainsSpatialAudio(asset: asset)) {
		fail("the tracks of a spatial audio recording are not found")
	}
	do {
		let info = try await CNAssetSpatialAudioInfo(asset: asset)
		if info.defaultSpatialAudioTrack !== ambisonic { fail("the default track is not the ambisonic one") }
		// Darling's AVAudioMix has no parameters to compare, so this only shows that the call does not crash.
		_ = info.audioMix(effectIntensity: 0.5, renderingStyle: .cinematic)
	} catch {
		fail("init refuses a spatial audio asset: \(error)")
	}
}
#endif

let directory = FileManager.default.temporaryDirectory
	.appendingPathComponent("cinematic-\(getpid())")
do { try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true) } catch {
	fail("cannot create \(directory.path): \(error)")
}
let wave = directory.appendingPathComponent("stereo.wav")
writeStereoWave(to: wave)

let plain: AVURLAsset = AVURLAsset(url: wave)
// Without this the refusal below would prove nothing.
if plain.tracks(withMediaType: .audio).count != 1 { fail("the WAV file has no audio track") }
await expectRefused(plain, "a stereo WAV file")
let missing: AVURLAsset = AVURLAsset(url: directory.appendingPathComponent("missing.mov"))
await expectRefused(missing, "a missing file")
let caf = directory.appendingPathComponent("ambisonic.caf")
writeAmbisonicCaf(to: caf)
let ambisonicOnly: AVURLAsset = AVURLAsset(url: caf)
if ambisonicOnly.tracks(withMediaType: .audio).count != 1 { fail("the CAF file has no audio track") }
await expectRefused(ambisonicOnly, "a lone ambisonic track")

let styles: [CNSpatialAudioRenderingStyle] = [.cinematic, .studio, .inFrame, .cinematicBackgroundStem,
	.cinematicForegroundStem, .studioForegroundStem, .inFrameForegroundStem, .standard, .studioBackgroundStem,
	.inFrameBackgroundStem]
if styles.map({ $0.rawValue }) != Array(0..<10) { fail("rendering styles \(styles.map { $0.rawValue })") }
#if DARLING
if dlopen("/System/iOSSupport/System/Library/Frameworks/Cinematic.framework/Versions/A/Cinematic", RTLD_NOW) == nil {
	fail("the Mac Catalyst path does not load")
}
await spatialLayouts()
#endif

try? FileManager.default.removeItem(at: wave)
try? FileManager.default.removeItem(at: caf)
try? FileManager.default.removeItem(at: directory)
print("PASS")
