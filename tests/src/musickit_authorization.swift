// The authorization of MusicKit. Built on macOS with
//   swiftc -swift-version 5 -target arm64-apple-macos15.0 musickit_authorization.swift
// and then run on macOS and in Darling.
import Foundation
import MusicKit

var failures = 0
func check(_ passed: Bool, _ what: String) {
	if !passed { print("FAIL:", what); failures += 1 }
}

let all: [MusicAuthorization.Status] = [.notDetermined, .denied, .restricted, .authorized]
check(all.map(\.rawValue) == ["notDetermined", "denied", "restricted", "authorized"], "raw values")
check(Set(all).count == 4, "statuses differ")

// On macOS the answer depends on the user, and the request can show a dialog.
if FileManager.default.fileExists(atPath: "/Volumes/SystemRoot") {
	check(MusicAuthorization.currentStatus == .restricted, "current status")
	let answer = await MusicAuthorization.request()
	check(answer == .restricted, "answer to the request")
}
print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
