// The Swift part of HealthKit. Built on macOS with
//   swiftc -swift-version 5 -target arm64-apple-macos15.0 healthkit_swift.swift
// and then run on macOS and in Darling.
import Foundation
import HealthKit

var failures = 0
func check(_ passed: Bool, _ what: String) {
	if !passed { print("FAIL:", what); failures += 1 }
}

let date = Date(timeIntervalSinceReferenceDate: 1000)
let state = HKStateOfMind(date: date, kind: .dailyMood, valence: 0.5, labels: [.happy, .calm, .happy], associations: [.work, .family])
check(state.labels == [.happy, .calm, .happy], "labels keep their order and duplicates")
check(state.associations == [.work, .family], "associations")
check(state.valenceClassification == .pleasant && state.kind == .dailyMood && state.startDate == date, "other properties")
check(state.metadata == nil, "no metadata")
check(HKStateOfMind(date: date, kind: .momentaryEmotion, valence: 0, labels: [], associations: []).labels.isEmpty, "no labels")

// On macOS this call ends a program that does not say in its Info.plist why it needs health data.
if FileManager.default.fileExists(atPath: "/Volumes/SystemRoot") {
	let type = HKObjectType.categoryType(forIdentifier: .mindfulSession)!
	do {
		try await HKHealthStore().requestAuthorization(toShare: [type], read: [type])
		check(false, "authorization without health data")
	} catch {
		check((error as? HKError)?.code == .errorHealthDataUnavailable, "error of the authorization")
	}
}
print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
