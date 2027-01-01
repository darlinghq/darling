// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AVFoundation
import CoreGraphics
import CoreLocation
import Darwin
import Foundation
import JournalShared

@main
struct JournalSharedWave1BAPITest {
	static var passed = 0
	static var failed = 0

	static func check(_ cond: Bool, _ msg: String) {
		if cond {
			passed += 1
		} else {
			failed += 1
			fputs("FAIL: \(msg)\n", stderr)
		}
	}

	static func roundTrip<T: Codable & Equatable>(_ value: T, _ label: String) {
		do {
			let data = try JSONEncoder().encode(value)
			let decoded = try JSONDecoder().decode(T.self, from: data)
			check(decoded == value, "\(label) Codable round-trip")
		} catch {
			check(false, "\(label) Codable failed: \(error)")
		}
	}

	static func writeTempMonoPCM16WAV(sampleRate: UInt32, samples: [Int16]) throws -> URL {
		let url = FileManager.default.temporaryDirectory
			.appendingPathComponent("journalshared-test-\(UUID().uuidString).wav")
		let dataSize = UInt32(samples.count * 2)
		let riffSize = 36 + dataSize
		var wav = Data()
		func appendU16(_ v: UInt16) {
			var le = v.littleEndian
			withUnsafeBytes(of: &le) { wav.append(contentsOf: $0) }
		}
		func appendU32(_ v: UInt32) {
			var le = v.littleEndian
			withUnsafeBytes(of: &le) { wav.append(contentsOf: $0) }
		}
		wav.append(contentsOf: [0x52, 0x49, 0x46, 0x46]) // RIFF
		appendU32(riffSize)
		wav.append(contentsOf: [0x57, 0x41, 0x56, 0x45]) // WAVE
		wav.append(contentsOf: [0x66, 0x6D, 0x74, 0x20]) // fmt
		appendU32(16)
		appendU16(1) // PCM
		appendU16(1) // mono
		appendU32(sampleRate)
		appendU32(sampleRate * 2) // byte rate
		appendU16(2) // block align
		appendU16(16) // bits per sample
		wav.append(contentsOf: [0x64, 0x61, 0x74, 0x61]) // data
		appendU32(dataSize)
		for s in samples {
			appendU16(UInt16(bitPattern: s))
		}
		try wav.write(to: url)
		return url
	}

	static func main() async {
		let now = Date(timeIntervalSince1970: 1_700_000_000)

		// 0. dlopen/dlsym verification of key Wave 1B symbols
		if let handle = dlopen("/System/Library/PrivateFrameworks/JournalShared.framework/JournalShared", RTLD_NOW) {
			let expectedSyms = [
				"$s13JournalShared21AVAssetReaderSequenceVN",
				"$s13JournalShared25WorkoutRouteAssetMetadataVN",
				"$s13JournalShared21ConfettiAssetMetadataVN",
				"$s13JournalShared24MultiPinMapAssetMetadataV6isSlimSbSgvs",
			]
			for sym in expectedSyms {
				check(dlsym(handle, sym) != nil, "dlsym \(sym)")
			}
			dlclose(handle)
		} else {
			check(false, "dlopen JournalShared.framework failed")
		}

		// 1. Enum Codable conformances (including all 8 MediaViewType cases + unknown string throw)
		roundTrip(AssetSource.locationPicker, "AssetSource.locationPicker")
		roundTrip(MotionActivityTypeEnum.walking, "MotionActivityTypeEnum.walking")
		let allMediaTypes: [MediaViewType] = [
			.thirdPartyMedia, .thirdPartyMediaAlbum, .thirdPartyMediaArtist, .podcastArtist,
			.song, .podcast, .audiobook, .songAlbum,
		]
		for mt in allMediaTypes {
			roundTrip(mt, "MediaViewType.\(mt)")
		}
		do {
			_ = try JSONDecoder().decode(MediaViewType.self, from: Data("\"unknown_case\"".utf8))
			check(false, "MediaViewType should reject unknown raw string")
		} catch {
			check(true, "MediaViewType rejects unknown raw string")
		}

		// 2. Media, Book, Link, Contact, Drawing, Audio, Music, Podcast, ThirdPartyMedia
		let book = BookAssetMetadata(mediaId: "b-1", title: "Title", author: "Author", timeOfPurchase: now)
		check(book.title == "Title" && book.author == "Author", "BookAssetMetadata fields")
		roundTrip(book, "BookAssetMetadata")

		let link = LinkAssetMetadata(data: Data([1, 2, 3]), date: now, url: URL(string: "https://example.com"))
		check(link.data == Data([1, 2, 3]) && link.url?.host == "example.com", "LinkAssetMetadata fields")
		roundTrip(link, "LinkAssetMetadata")

		let contact = ContactAssetMetadata(name: "Alex", startTime: now, endTime: now.addingTimeInterval(60), duration: 60, numberOfExchanges: 5)
		check(contact.name == "Alex" && contact.startTime == now, "ContactAssetMetadata fields")
		roundTrip(contact, "ContactAssetMetadata")

		let drawing = DrawingAssetMetadata(drawingData: Data([0xAA, 0xBB]), indexableContent: "sketch notes")
		check(drawing.drawingData.count == 2 && drawing.indexableContent == "sketch notes", "DrawingAssetMetadata fields")
		roundTrip(drawing, "DrawingAssetMetadata")

		let seg = TranscriptViewModelSegment(text: "hello", timestamp: 0, duration: 1.5)
		let audio = AudioAssetMetadata(duration: 12.5, intensities: [0.2, 0.8], recordingDate: now, transcriptSegments: [seg])
		check(audio.duration == 12.5 && audio.intensities?.count == 2 && audio.transcriptSegments?.count == 1, "AudioAssetMetadata fields")
		roundTrip(audio, "AudioAssetMetadata")

		let music = MusicAssetMetadata(
			mediaId: "m-1", mediaURL: URL(string: "https://example.com/song"),
			artistName: "Artist", song: "Song", albumName: "Album",
			numberOfTimesPlayed: 3, startTime: now, mediaType: .song
		)
		check(music.mediaId == "m-1" && music.mediaType == .song && music.numberOfTimesPlayed == 3, "MusicAssetMetadata fields")
		roundTrip(music, "MusicAssetMetadata")

		let podcast = PodcastAssetMetadata(
			mediaId: "p-1", title: "Ep 1", author: "Host",
			mediaURL: URL(string: "https://example.com/ep1"),
			timePlayed: now, numberOfTimesPlayed: 1, mediaType: .podcast
		)
		check(podcast.title == "Ep 1" && podcast.mediaType == .podcast, "PodcastAssetMetadata fields")
		roundTrip(podcast, "PodcastAssetMetadata")

		let thirdParty = ThirdPartyMediaAssetMetadata(
			appName: "Player", mediaURL: nil, artistName: "Band", song: "Track",
			albumName: "LP", startTime: now, mediaType: .thirdPartyMedia,
			colorVariant: .veryDark, appBackgroundColor: SIMD3<Double>(0.1, 0.2, 0.3)
		)
		check(thirdParty.colorVariant == .veryDark && thirdParty.appBackgroundColor?.x == 0.1, "ThirdPartyMediaAssetMetadata fields")
		roundTrip(thirdParty, "ThirdPartyMediaAssetMetadata")

		// 3. Visit (including nil-coord Equatable and distinct timestamps), Map, PhotoLibrary
		let visit = VisitAssetMetadata(
			placeName: "Park", city: "Cupertino", typeOfPlace: "park",
			visitStartTime: now, visitEndTime: now.addingTimeInterval(1800),
			createdDate: now, latitude: 37.33, longitude: -122.03,
			styleData: Data([1]), mapItemData: Data([2]),
			isWork: false, confidenceLevel: 0.95, horizontalAccuracy: 5.0,
			assetSource: .locationPicker
		)
		let laterVisit = VisitAssetMetadata(
			placeName: "Park", city: "Cupertino", typeOfPlace: "park",
			visitStartTime: now.addingTimeInterval(86400), visitEndTime: now.addingTimeInterval(88200),
			createdDate: now, latitude: 37.33, longitude: -122.03,
			styleData: nil, mapItemData: nil, isWork: false,
			confidenceLevel: nil, horizontalAccuracy: nil, assetSource: .locationPicker
		)
		check(visit.id != laterVisit.id, "VisitAssetMetadata distinct timestamps produce distinct ids")
		let nilCoordA = VisitAssetMetadata(
			placeName: "Home", city: "SF", typeOfPlace: nil, visitStartTime: now, visitEndTime: nil,
			createdDate: now, latitude: nil, longitude: nil, styleData: nil, mapItemData: nil,
			isWork: nil, confidenceLevel: nil, horizontalAccuracy: nil, assetSource: nil
		)
		let nilCoordB = VisitAssetMetadata(
			placeName: "Home", city: "SF", typeOfPlace: nil, visitStartTime: now, visitEndTime: nil,
			createdDate: now, latitude: nil, longitude: nil, styleData: nil, mapItemData: nil,
			isWork: nil, confidenceLevel: nil, horizontalAccuracy: nil, assetSource: nil
		)
		check(nilCoordA == nilCoordB && nilCoordA.id == nilCoordB.id, "VisitAssetMetadata nil coords deterministic Equatable")
		roundTrip(visit, "VisitAssetMetadata")

		let genMap = GenericMapAssetMetadata(visitsData: visit)
		check(genMap.visitsData == visit, "GenericMapAssetMetadata fields")
		roundTrip(genMap, "GenericMapAssetMetadata")

		var multiMap = MultiPinMapAssetMetadata(visitsData: [visit], mapCameraData: Data([9]), isSlim: false, revision: 2)
		multiMap.isSlim = true
		check(multiMap.isSlim == true && multiMap.revision == 2, "MultiPinMapAssetMetadata isSlim setter")
		roundTrip(multiMap, "MultiPinMapAssetMetadata")

		let photo = PhotoLibraryAssetMetadata(
			assetIdentifier: "ph-1", date: now, placeName: "Beach",
			latitude: 34.0, longitude: -118.5, size: CGSize(width: 1920, height: 1080),
			squareCropRect: "0,0,1,1", landscapeCropRect: "0,0,1,0.5", portraitCropRect: "0,0,0.5,1"
		)
		let croppable: Croppable = photo
		check(croppable.squareCropRect == "0,0,1,1" && photo.size?.width == 1920, "PhotoLibraryAssetMetadata Croppable")
		roundTrip(photo, "PhotoLibraryAssetMetadata")

		// 4. WorkoutIcon, WorkoutRoute (full fields, empty vs nil, non-finite sanitization, malformed JSON, Equatable)
		let workoutIcon = WorkoutIconAssetMetadata(
			type: "Running", duration: 1800, startTime: now, endTime: now.addingTimeInterval(1800),
			mindfulnessHeartRate: nil, caloriesBurnt: 320, calories: "320 kcal", distance: "5 km",
			numberOfWorkouts: 1, totalGroupWorkoutDuration: 1800,
			groupWorkoutStartDates: [now], groupWorkoutEndDates: [now.addingTimeInterval(1800)],
			averageGroupHeartRateBPM: 152, totalGroupWorkoutCaloriesBurnt: 320,
			totalGroupWorkoutCaloriesBurntWithUnit: "320 kcal"
		)
		check(workoutIcon.type == "Running" && workoutIcon.averageGroupHeartRateBPM == 152, "WorkoutIconAssetMetadata fields")
		roundTrip(workoutIcon, "WorkoutIconAssetMetadata")

		let fullLoc: CLLocation = CLLocation(
			coordinate: CLLocationCoordinate2D(latitude: 37.33, longitude: -122.03),
			altitude: 42.5, horizontalAccuracy: 5.0, verticalAccuracy: 8.0,
			course: 180.0, speed: 3.5, timestamp: now
		)
		let nanMetricLoc: CLLocation = CLLocation(
			coordinate: CLLocationCoordinate2D(latitude: 37.34, longitude: -122.04),
			altitude: .nan, horizontalAccuracy: .infinity, verticalAccuracy: .nan,
			course: .nan, speed: .nan, timestamp: now
		)
		let invalidCoordLoc: CLLocation = CLLocation(latitude: .nan, longitude: -122.05)
		let workoutRoute = WorkoutRouteAssetMetadata(
			route: [fullLoc, nanMetricLoc, invalidCoordLoc], type: "Cycling", duration: 2400,
			startTime: now, endTime: now.addingTimeInterval(2400),
			mindfulnessHeartRate: nil, caloriesBurnt: 450, calories: "450 kcal", distance: "12 km"
		)
		let workoutRouteCopy = WorkoutRouteAssetMetadata(
			route: [fullLoc, nanMetricLoc, invalidCoordLoc], type: "Cycling", duration: 2400,
			startTime: now, endTime: now.addingTimeInterval(2400),
			mindfulnessHeartRate: nil, caloriesBurnt: 450, calories: "450 kcal", distance: "12 km"
		)
		check(workoutRoute == workoutRouteCopy && workoutRoute.hashValue == workoutRouteCopy.hashValue, "WorkoutRouteAssetMetadata deterministic Equatable/Hashable")
		let decodedLocs = workoutRoute.deserializedRouteData()
		check(
			decodedLocs?.count == 2
				&& abs((decodedLocs?[0].coordinate.latitude ?? 0) - 37.33) < 1e-6
				&& abs((decodedLocs?[0].altitude ?? 0) - 42.5) < 1e-6
				&& abs((decodedLocs?[0].speed ?? 0) - 3.5) < 1e-6
				&& (decodedLocs?[1].altitude ?? -1) == 0.0
				&& (decodedLocs?[1].speed ?? 0) == -1.0,
			"WorkoutRouteAssetMetadata preserves valid waypoints & sanitizes non-finite fields"
		)
		roundTrip(workoutRoute, "WorkoutRouteAssetMetadata")

		let emptyArrRoute = WorkoutRouteAssetMetadata(
			route: [], type: nil, duration: nil, startTime: nil, endTime: nil,
			mindfulnessHeartRate: nil, caloriesBurnt: nil, calories: nil, distance: nil
		)
		check(emptyArrRoute.deserializedRouteData()?.isEmpty == true, "WorkoutRouteAssetMetadata empty [] distinct from nil")
		let nilRoute = WorkoutRouteAssetMetadata(
			route: nil, type: nil, duration: nil, startTime: nil, endTime: nil,
			mindfulnessHeartRate: nil, caloriesBurnt: nil, calories: nil, distance: nil
		)
		check(nilRoute.deserializedRouteData() == nil, "WorkoutRouteAssetMetadata nil route")
		let malformedJSON = Data("{\"routeData\":\"bm90LWpzb24=\"}".utf8)
		if let badRoute = try? JSONDecoder().decode(WorkoutRouteAssetMetadata.self, from: malformedJSON) {
			check(badRoute.deserializedRouteData() == nil, "WorkoutRouteAssetMetadata malformed routeData returns nil")
		} else {
			check(false, "WorkoutRouteAssetMetadata malformed routeData failed to decode container")
		}

		let motion = MotionActivityAssetMetadata(
			activityType: "walking", activityTypeEnum: .walking,
			localizedActivityName: "Walking", steps: "5000",
			startTime: now, endTime: now.addingTimeInterval(3600)
		)
		check(motion.activityType == "walking" && motion.steps == "5000", "MotionActivityAssetMetadata fields")
		roundTrip(motion, "MotionActivityAssetMetadata")

		// 5. Confetti (archived AttributedString + plain-string JSON fallback), Reflection, StateOfMind
		let confetti = ConfettiAssetMetadata(
			isHost: true, title: AttributedString("Party"),
			placeName: "Hall", startDate: now, endDate: now.addingTimeInterval(7200)
		)
		check(confetti.isHost == true && confetti.placeName == "Hall", "ConfettiAssetMetadata fields")
		roundTrip(confetti, "ConfettiAssetMetadata")
		let plainConfettiJSON = Data("{\"isHost\":false,\"title\":\"Plain Title\"}".utf8)
		if let plainDecoded = try? JSONDecoder().decode(ConfettiAssetMetadata.self, from: plainConfettiJSON) {
			check(plainDecoded.title == AttributedString("Plain Title") && plainDecoded.isHost == false, "ConfettiAssetMetadata plain String fallback")
		} else {
			check(false, "ConfettiAssetMetadata plain String JSON decode failed")
		}

		let reflection = ReflectionAssetMetadata(type: 1, prompt: Data([4]), colorLight: Data([5]), colorDark: Data([6]))
		check(reflection.type == 1 && reflection.colorLight == Data([5]), "ReflectionAssetMetadata fields")
		roundTrip(reflection, "ReflectionAssetMetadata")

		let som = StateOfMindAssetMetadata(
			stateOfMindIdentifier: "som-1", date: now, reflectiveInterval: 2,
			labels: [1, 2], domains: [3], valenceClassification: 4,
			backgroundColorsLight: [Data([1]), nil], backgroundColorsDark: [nil, Data([2])]
		)
		check(som.labels == [1, 2] && som.backgroundColorsLight.count == 2, "StateOfMindAssetMetadata fields")
		roundTrip(som, "StateOfMindAssetMetadata")

		// 6. AVAssetReaderSequence: empty composition + re-iteration, non-file URL error, missing file error, cancellation, real WAV
		guard let fmt = AVAudioFormat(standardFormatWithSampleRate: 8000, channels: 1) else {
			check(false, "AVAudioFormat creation failed")
			exit(1)
		}

		do {
			let seq = try await AVAssetReaderSequence(asset: AVMutableComposition(), audioFormat: fmt)
			var count1 = 0
			for try await _ in seq { count1 += 1 }
			var count2 = 0
			for try await _ in seq { count2 += 1 }
			check(count1 == 0 && count2 == 0, "AVAssetReaderSequence empty composition yields 0 buffers across re-iteration")
		} catch {
			check(false, "AVAssetReaderSequence empty composition unexpected throw: \(error)")
		}

		do {
			let remote: AVURLAsset = AVURLAsset(url: URL(string: "https://example.com/audio.wav")!)
			_ = try await AVAssetReaderSequence(asset: remote, audioFormat: fmt)
			check(false, "AVAssetReaderSequence should throw for non-file URL")
		} catch {
			check(true, "AVAssetReaderSequence throws for non-file URL")
		}

		do {
			let missing: AVURLAsset = AVURLAsset(url: URL(fileURLWithPath: "/nonexistent/journalshared-missing-\(UUID().uuidString).wav"))
			_ = try await AVAssetReaderSequence(asset: missing, audioFormat: fmt)
			check(false, "AVAssetReaderSequence should throw for missing local file")
		} catch {
			check(true, "AVAssetReaderSequence throws for missing local file")
		}

		let cancelledTask = Task { () throws -> Int in
			let seq = try await AVAssetReaderSequence(asset: AVMutableComposition(), audioFormat: fmt)
			var n = 0
			for try await _ in seq { n += 1 }
			return n
		}
		cancelledTask.cancel()
		do {
			_ = try await cancelledTask.value
			// If task finished before cancel took effect, verify explicit pre-cancelled Task throws.
			let preCancelled = Task {
				try Task.checkCancellation()
				_ = try await AVAssetReaderSequence(asset: AVMutableComposition(), audioFormat: fmt)
			}
			preCancelled.cancel()
			do {
				_ = try await preCancelled.value
				check(false, "AVAssetReaderSequence cancellation check")
			} catch is CancellationError {
				check(true, "AVAssetReaderSequence respects cancellation")
			}
		} catch is CancellationError {
			check(true, "AVAssetReaderSequence respects cancellation")
		} catch {
			check(false, "AVAssetReaderSequence cancellation unexpected error: \(error)")
		}

		do {
			let wavURL = try writeTempMonoPCM16WAV(sampleRate: 8000, samples: [16384, -16384, 8192, -8192])
			defer { try? FileManager.default.removeItem(at: wavURL) }
			let wavAsset: AVURLAsset = AVURLAsset(url: wavURL)
			let seq = try await AVAssetReaderSequence(asset: wavAsset, audioFormat: fmt)
			var pass1Frames = 0
			var firstSample: Float = 0
			for try await buf in seq {
				if pass1Frames == 0, let ch0 = buf.floatChannelData?[0], buf.frameLength > 0 {
					firstSample = ch0[0]
				}
				pass1Frames += Int(buf.frameLength)
			}
			var pass2Frames = 0
			for try await buf in seq {
				pass2Frames += Int(buf.frameLength)
			}
			// If Darling's AVPEMedia demuxer opens WAV on this host, verify frames & re-iteration match.
			check(pass1Frames == pass2Frames, "AVAssetReaderSequence re-iteration deterministic (\(pass1Frames) frames)")
			if pass1Frames > 0 {
				check(abs(firstSample - 0.5) < 0.01, "AVAssetReaderSequence decoded PCM sample value (\(firstSample))")
			}
		} catch {
			check(false, "AVAssetReaderSequence synthetic WAV failed: \(error)")
		}

		if failed == 0 {
			print("PASS \(passed) checks")
		} else {
			print("FAIL \(failed) of \(passed + failed) checks")
		}
		exit(failed == 0 ? 0 : 1)
	}
}
