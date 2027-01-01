// AppSubscriptions, FaceTimeMacHelperCore, TelephonyUI, ScreenContinuityServices and SPShared. The frameworks are
// private, so this checks Darling's own behaviour.
import AppAnalytics
import AppSubscriptions
import Combine
import CoreGraphics
import FaceTimeMacHelperCore
import Foundation
import SPShared
import ScreenContinuityServices
import TelephonyUI

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

let json = #"{"a":1,"b":true,"c":"x","d":[1.5,null,{"e":18446744073709551615}],"f":{}}"#.data(using: .utf8)!
func object(_ data: Data) -> NSDictionary? { (try? JSONSerialization.jsonObject(with: data)) as? NSDictionary }
func roundTrip<T: Codable>(_ type: T.Type) {
	let value = try? JSONDecoder().decode(type, from: json)
	let again = value.flatMap { try? JSONEncoder().encode($0) }
	check(again.flatMap(object) == object(json), "\(type) round-trips")
	check((try? JSONDecoder().decode(type, from: Data("[1]".utf8))) == nil, "\(type) rejects an array")
}
roundTrip(PlacementData.self)
roundTrip(PlacementClickData.self)
roundTrip(PlacementImpressionData.self)
roundTrip(UserSubscriptionContextData.self)

func event<T: DataEventType>(_ value: T) -> NSDictionary? {
	(try? value.toDict(timestampGranularity: .hour)).map { $0 as NSDictionary }
}
let context = try? JSONDecoder().decode(UserSubscriptionContextData.self, from: json)
check(context.flatMap(event) == object(json), "the context is a part of an event")

final class Player: NSObject, SoundEventPlayerProtocol {}
final class Helper: MacHelper {
	var calls: [String] = []
	let soundEventPlayer: any SoundEventPlayerProtocol = Player()
	func showContactPreviewPopover(sceneIdentifier: String, url: URL, rect: CGRect) {
		calls.append("show \(sceneIdentifier) \(url.path) \(rect.width)")
	}
	func setPreventsApplicationTerminationWhenModal(sceneIdentifier: String) { calls.append("modal \(sceneIdentifier)") }
	func openHelp(_ anchor: String, inBook book: String?) { calls.append("help \(anchor) \(book ?? "-")") }
}
let helper = Helper()
let abstract: any MacHelper = helper
abstract.showContactPreviewPopover(sceneIdentifier: "s", url: URL(fileURLWithPath: "/p"), rect: CGRect(x: 0, y: 0, width: 3, height: 4))
abstract.setPreventsApplicationTerminationWhenModal(sceneIdentifier: "s")
abstract.openHelp("a", inBook: nil)
check(helper.calls == ["show s /p 3.0", "modal s", "help a -"], "MacHelper dispatches")
check(abstract.soundEventPlayer is Player, "MacHelper gives its sound player")
check(MemoryLayout<any MacHelper>.size == 40, "MacHelper is not class-bound")

// Nothing makes a launch request, so this only checks that the getter links.
let requestType: (ContinuityLaunchRequest) -> String = { $0.type }
_ = requestType

actor Log {
	var entries: [Int] = []
	func add(_ entry: Int) { entries.append(entry) }
}
let log = Log()
let queue = TaskQueue()
var last: Task<Void, Never>?
for i in 0..<10 {
	last = queue.async(priority: i % 2 == 0 ? .low : .high) {
		await log.add(i)
		try? await Task.sleep(nanoseconds: UInt64(10 - i) * 2_000_000)
		await log.add(i)
	}
}
await last?.value
let entries = await log.entries
check(entries == (0..<10).flatMap { [$0, $0] }, "TaskQueue runs one closure at a time, in order: \(entries)")

struct Failed: Error {}
var results: [String] = []
func record<F: Error>(_ result: Result<Int, F>) {
	switch result {
	case .success(let value): results.append("\(value)")
	case .failure: results.append("failure")
	}
}
Just(1).oneshot(record)
Fail<Int, Failed>(error: Failed()).oneshot(record)
Empty<Int, Never>().oneshot(record)
[2, 3].publisher.oneshot(record)
check(results == ["1", "failure", "2"], "oneshot gives one result: \(results)")

final class Token {}
weak var held: Token?
var cancelled = false
let subject = PassthroughSubject<Int, Never>()
results = []
do {
	let token = Token()
	held = token
	subject.handleEvents(receiveCancel: { cancelled = true }).oneshot { record($0); _ = token }
}
check(held != nil && results.isEmpty, "oneshot waits for the value")
subject.send(4)
subject.send(5)
check(results == ["4"], "oneshot ignores later values: \(results)")
check(cancelled, "oneshot cancels its subscription")
check(held == nil, "oneshot releases the closure")

let launchTypes = [ContinuityLaunchRequest.appLaunchType, ContinuityLaunchRequest.widgetLaunchType,
	ContinuityLaunchRequest.notificationLaunchType, ContinuityLaunchRequest.liveActivityLaunchType]
check(Set(launchTypes).count == 4 && !launchTypes.contains(""), "the launch types differ")
let request = try? ContinuityLaunchRequest(decoding: Data(#"{"type":"x"}"#.utf8))
check(request?.type == "x", "a launch request keeps its type")
check(request?.translateIfNeeded().type == "x", "translation leaves the request unchanged")
check((try? ContinuityLaunchRequest(decoding: Data("[1]".utf8))) == nil, "a launch request rejects an array")

exit(failures == 0 ? 0 : 1)
