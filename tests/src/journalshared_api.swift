// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Regression test for JournalShared.framework Wave 1A core Swift APIs.
// Prints PASS when all checks succeed; exit code is the number of failed checks.

import AVFoundation
import CloudKit
import CoreData
import CoreGraphics
import CoreSpotlight
import Darwin
import FeatureFlags
import Foundation
import JournalShared
import UniformTypeIdentifiers

private struct VersionedItem: MinimumSupportedVersion {
	let minimumSupportedVersion: JournalAppVersion
}

private struct DummyCodable: Codable, Equatable {
	let name: String
	let count: Int
}

private final class DummySearchable: SpotlightSearchable {
	func searchableItemAttributeSet() -> CSSearchableItemAttributeSet? {
		nil
	}
}

private struct DummyCroppable: Croppable {
	let squareCropRect: String? = "0,0,1,1"
	let portraitCropRect: String? = nil
	let landscapeCropRect: String? = "0,0,2,1"
}

@main
struct JournalSharedAPITest {
	static func main() async {
		var failures: Int32 = 0
		var passed: Int32 = 0
		func check(_ condition: Bool, _ label: String, _ line: Int = #line) {
			if !condition {
				print("FAIL line \(line): \(label)")
				failures += 1
			} else {
				passed += 1
			}
		}

		// 1. Core enums & versioning
		check(JournalAppVersion.none < JournalAppVersion.fall2025, "JournalAppVersion ordering")
		check(JournalAppVersion.current == .fall2025, "JournalAppVersion.current")
		check(VersionedItem(minimumSupportedVersion: .fall2025).isEditingSupported, "MinimumSupportedVersion.isEditingSupported")
		_ = JournalFeatureFlags.search.isEnabled
		check(AssetType.photo.tokenTypeIdentifier == .photo && AssetType.photo.allowedInGrid, "AssetType photo")
		check(AssetType.audio.tokenTypeIdentifier == .audio && !AssetType.audio.allowedInGrid, "AssetType audio")
		check(AssetType.mediaTypes == [.music, .podcast, .thirdPartyMedia], "AssetType.mediaTypes")
		check(AssetSource(rawValue: AssetSource.cameraPicker.rawValue) == .cameraPicker, "AssetSource rawValue")
		check(AssetPlacement(2) == .grid(2) && AssetPlacement(2).sortIndex == 2, "AssetPlacement grid")
		check(AssetPlacement(-1) == .hidden && AssetPlacement(AssetPlacement.maxGridCount) == .canvas, "AssetPlacement bounds")
		check(EntryDateSource(rawValue: EntryDateSource.moment.rawValue) == .moment, "EntryDateSource rawValue")
		check(UnsupportedEntryMode.allCases.count == 5, "UnsupportedEntryMode allCases")
		check(AnalyticsEndpointName.allCases.count == 5 && AnalyticsEndpointName.staging.id == "staging", "AnalyticsEndpointName Identifiable")
		check(TokenTypeIdentifier.bookmarked.initialSuggestionsRankOrder < TokenTypeIdentifier.textOnly.initialSuggestionsRankOrder, "TokenTypeIdentifier rank")
		check(MapSize.grid.description == "grid", "MapSize CustomStringConvertible")
		check(SidebarPreferences.Brick.places != .insights, "SidebarPreferences.Brick")
		check(AssetCatalogColor(rawValue: AssetCatalogColor.primary.rawValue) == .primary, "AssetCatalogColor RawRepresentable")

		// 2. Sort order & preferences
		EntriesSortOrder.timeline = .momentDate
		check(EntriesSortOrder.timeline == .momentDate && EntriesSortOrder.timeline.getSortDescriptors().first?.key == "momentDate", "EntriesSortOrder timeline")
		EntriesSortOrder.timeline = .entryDate
		check(EntriesSortOrder.timeline.getSortDescriptors().first?.key == "entryDate", "EntriesSortOrder restore")

		// 3. ProtectedData & AppleAccountManager
		check(ProtectedData.shared.isAvailable && ProtectedData.shared.state == .available, "ProtectedData available")
		await ProtectedData.shared.suspendUntilProtectedDataIsAvailable()
		var states: [ProtectedData.ProtectedDataState] = []
		for await s in ProtectedData.shared.stateStream {
			states.append(s)
		}
		check(states == [.available], "ProtectedData stateStream")

		let acct = AppleAccountManager.shared
		acct.updateAccountStatusCache()
		let status = await acct.getAccountStatus()
		check(status == .signedOut && acct.accountStatus == .signedOut, "AppleAccountManager status")

		// 4. FileStoreConfiguration, CloudKitStackConfiguration, TTR, AudioIntensityProcessor
		let storeCfg = FileStoreConfiguration(location: .staging, fileProtectionClass: .completeUntilFirstUserAuthentication)
		check(storeCfg.getAttachmentURL(from: "../escape/photo.jpg").lastPathComponent == "photo.jpg", "FileStoreConfiguration sanitizes attachment path")
		for badID in ["..", "foo/..", ".", "/", ""] {
			let url = storeCfg.getAttachmentURL(from: badID)
			check(url.deletingLastPathComponent().standardizedFileURL == storeCfg.assetStorageDirectoryURL.standardizedFileURL && url.lastPathComponent == "_", "FileStoreConfiguration rejects traversal '\(badID)'")
		}
		check(storeCfg.assetStorageDirectoryURL.path.contains("JournalShared-Staging"), "FileStoreConfiguration staging path")

		let ckCfg = CloudKitStackConfiguration(storeFileProtectionType: .completeUntilFirstUserAuthentication, environment: .production)
		check(ckCfg.storeFileProtectionType == .completeUntilFirstUserAuthentication, "CloudKitStackConfiguration init")
		check(CloudKitStackConfiguration.zone.zoneID.zoneName == "JournalSharedZone", "CloudKitStackConfiguration.zone")
		_ = ckCfg.createContainer(options: nil)

		let ttrURL = TapToRadarUtilities.generateTapToRadarURL(
			for: .journaliOS,
			title: "Test Issue",
			description: "Repro",
			classification: .otherBug,
			attachments: ["/tmp/a.log"]
		)
		check(ttrURL?.scheme == "tap-to-radar" && ttrURL?.absoluteString.contains("Test") == true, "TapToRadarUtilities URL")
		let ttrInfo = TTRInfo(alertTitle: "Alert", alertMessage: "Msg", radarTitle: "Radar", errorDescription: nil, classification: .crashHangDataLoss)
		check(ttrInfo.alertTitle == "Alert" && ttrInfo.classification == .crashHangDataLoss, "TTRInfo")

		let hrStyle: WorkoutHeartRateFormatStyle = .beatsPerMinute
		check(hrStyle.format(72.4) == "72 BPM" && hrStyle.format(.nan) == "0 BPM", "WorkoutHeartRateFormatStyle")

		let seg = TranscriptViewModelSegment(text: "Hello", timestamp: 1.5, duration: 2.0)
		if let segData = seg.asData, let decodedSeg = segData.asObject(of: TranscriptViewModelSegment.self) {
			check(decodedSeg == seg, "TranscriptViewModelSegment Encodable/Decodable round-trip")
		} else {
			check(false, "TranscriptViewModelSegment round-trip failed")
		}

		let streak = StreakEvent(entryID: UUID(), date: Date(timeIntervalSince1970: 1_700_000_000))
		check(streak.asData?.asObject(of: StreakEvent.self) == streak, "StreakEvent round-trip")

		let audioProc = AudioIntensityProcessor()
		check(audioProc.outputRate == 30.0, "AudioIntensityProcessor outputRate")
		if let fmt = AVAudioFormat(standardFormatWithSampleRate: 44100, channels: 2),
		   let pcm = AVAudioPCMBuffer(pcmFormat: fmt, frameCapacity: 2),
		   let ch = pcm.floatChannelData {
			pcm.frameLength = 2
			ch[0][0] = 0.5
			ch[0][1] = .nan
			ch[1][0] = -0.5
			ch[1][1] = .infinity
			let (rms, peak) = audioProc.process(buffer: pcm)
			check(rms.count == 1 && peak.count == 1 && abs(rms[0] - 0.5) < 0.001 && abs(peak[0] - 0.5) < 0.001, "AudioIntensityProcessor stereo + non-finite filtering")
			ch[0][0] = .nan
			ch[1][0] = .nan
			let (nanRms, nanPeak) = audioProc.process(buffer: pcm)
			check(nanRms == [0] && nanPeak == [0], "AudioIntensityProcessor all-NaN buffer")
		}

		let croppable: any Croppable = DummyCroppable()
		check(croppable.squareCropRect == "0,0,1,1" && croppable.portraitCropRect == nil, "Croppable witness")
		let searchable: any SpotlightSearchable = DummySearchable()
		check(searchable.searchableItemAttributeSet() == nil, "SpotlightSearchable witness")

		// 5. Foundation, CoreData, CloudKit extensions
		let dummy = DummyCodable(name: "test", count: 7)
		check(dummy.asData?.asObject(of: DummyCodable.self) == dummy, "Encodable.asData + Data.asObject")
		let now = Date()
		check(now.isDateInToday && !now.isDateInYesterday, "Date.isDateInToday")
		let yesterday = Calendar.current.date(byAdding: .day, value: -1, to: now) ?? now.addingTimeInterval(-86400)
		check(yesterday.isDateInYesterday, "Date.isDateInYesterday")

		let attr = NSAttributedString(string: "Hello")
		if let attrData = attr.getAttributedStringAsData(), let restored = attrData.getAttributedString() {
			check(restored.string == "Hello", "NSAttributedString Data round-trip")
		} else {
			check(false, "NSAttributedString Data round-trip failed")
		}

		let boxed = "archived" as NSString
		if let boxedData = boxed.toData, let unboxed = NSString.create(from: boxedData) {
			check(unboxed == "archived", "NSCoding toData/create(from:) round-trip")
			check(NSNumber.create(from: boxedData) == nil, "NSCoding.create(from:) rejects class mismatch")
		} else {
			check(false, "NSCoding round-trip failed")
		}

		check(NSPredicate.timelineEntries.subpredicates.count == 4, "NSPredicate.timelineEntries")
		check(NSPredicate.timelineEntriesFor(journalID: UUID()).subpredicates.count == 2, "NSPredicate.timelineEntriesFor")
		check(NSPredicate.allJournalEntries.subpredicates.count == 2, "NSPredicate.allJournalEntries")

		let rec = CKRecord(recordType: "Entry", recordID: CKRecord.ID(recordName: "e1"))
		rec["secret"] = "value" as NSString
		check(!rec.encodedSystemFields.isEmpty, "CKRecord.encodedSystemFields")
		let encVal: String? = try? rec.encryptedValueForKey("secret", as: String.self)
		check(encVal == "value", "CKRecord.encryptedValueForKey")

		let handle = dlopen("/System/Library/PrivateFrameworks/JournalShared.framework/JournalShared", RTLD_NOW)
		check(handle != nil, "dlopen JournalShared")
		if let handle {
			let required = [
				"$s13JournalShared0A12FeatureFlagsO0cD00cD3KeyAAMc",
				"$s13JournalShared9AssetTypeOMn",
				"$s13JournalShared13ProtectedDataCMa",
				"$s13JournalShared19AppleAccountManagerCMa",
				"$s13JournalShared22FileStoreConfigurationVMa",
				"$sSo11NSPredicateC13JournalSharedE15timelineEntriesSo19NSCompoundPredicateCvgZ",
				"$sSo8CKRecordC13JournalSharedE19encodedSystemFields10Foundation4DataVvg",
			]
			for sym in required {
				check(dlsym(handle, sym) != nil, "dlsym \(sym)")
			}
			dlclose(handle)
		}

		check(passed >= 38 && failures == 0, "sanity check count")
		if failures == 0 {
			print("PASS \(passed) checks")
		}
		exit(failures)
	}
}
