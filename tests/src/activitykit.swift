// The core of ActivityKit. Apple's SDK for macOS has it from version 27.3, so the parts that do not depend on the system were
// checked in the simulator of iOS 26:
//   swiftc -swift-version 5 -sdk $(xcrun --sdk iphonesimulator --show-sdk-path) -target arm64-apple-ios26.0-simulator activitykit.swift
import ActivityKit
import Foundation

var failures = 0
func check(_ passed: Bool, _ what: String) {
	if !passed { print("FAIL:", what); failures += 1 }
}

struct Printing: ActivityAttributes {
	struct ContentState: Codable, Hashable { var page: Int }
	var name: String
}

let date = Date(timeIntervalSinceReferenceDate: 1000)
let content = ActivityContent(state: Printing.ContentState(page: 2), staleDate: date)
check(content.state.page == 2 && content.staleDate == date, "content")
check(content.relevanceScore == 0, "relevance score that is not given")
check(ActivityContent(state: content.state, staleDate: nil, relevanceScore: 5).relevanceScore == 5, "relevance score")

let policies: [ActivityUIDismissalPolicy] = [.default, .immediate, .after(date)]
let types: [PushType] = [.token, .channel("a")]
check(policies[0] != policies[1] && policies[2] == .after(date) && policies[2] != .after(date + 1), "dismissal policies")
check(types[0] == .token && types[1] == .channel("a") && types[1] != .channel("b"), "push types")
func finish(_ activity: Activity<Printing>) async {
	await activity.update(content)
	await activity.end(content, dismissalPolicy: .immediate)
	await activity.end(nil)
}

if FileManager.default.fileExists(atPath: "/Volumes/SystemRoot") {
	check(Activity<Printing>.activities.isEmpty, "no activities at the start")
	check(!ActivityAuthorizationInfo().areActivitiesEnabled, "activities are not enabled")
	do {
		await finish(try Activity.request(attributes: Printing(name: "a"), content: content))
		check(false, "a request without a place to show it")
	} catch ActivityAuthorizationError.unsupported {
	} catch {
		check(false, "error of the request")
	}
}
print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
