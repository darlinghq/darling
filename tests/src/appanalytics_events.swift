// AppAnalytics: when events are sent and what is in them. Passes with the framework of macOS 26.7.3, to which this program
// can be linked after it was compiled against Darling's module. Takes about five seconds.
import AppAnalytics
import Darwin
import Foundation

var failures = 0
func check(_ ok: Bool, _ name: String, _ got: Any = "") {
	print(ok ? "ok: \(name)" : "FAIL: \(name) \(got)")
	if !ok { failures += 1 }
}

struct Article: DataEventType {
	let title: String
	let when: Date
	static var requiresTrackingConsent: Bool { false }
}
struct Tracked: DataEventType { let word: String }
struct Diagnostic: DataEventType {
	let word: String
	static var requiresTrackingConsent: Bool { false }
	static var requiresDiagnosticsConsent: Bool { true }
}

protocol Simple: EventType {}
extension Simple {
	static var sessionGroup: SessionGroup { .default }
	static var samplingThreshold: Int? { nil }
	static var timestampGranularity: TimestampGranularity { .hour }
	static var timeDurationGranularity: TimeDurationGranularity { .seconds }
	static var requiresDiagnosticsConsent: Bool { false }
	static var requiresTrackingConsent: Bool { false }
}
struct Plain: Simple {}
struct Unlikely: Simple { static var samplingThreshold: Int? { -1 } }
struct NeedsConsent: Simple { static var requiresTrackingConsent: Bool { true } }
struct Read: Simple {
	let eventData = EventProperty<EventData>.required
	let articleData = EventProperty<Article>.required
}
struct Extra: Simple {
	let eventData = EventProperty<EventData>.optional
	let trackedData = EventProperty<Tracked>.optional
	let diagnosticData = EventProperty<Diagnostic>.optional
}
struct Timed: Simple { let timedData = EventProperty<TimedData>.required }
struct Exact: Simple {
	static var timeDurationGranularity: TimeDurationGranularity { .milliseconds }
	let timedData = EventProperty<TimedData>.required
}

final class Privacy: PrivacyValidationProviderType {
	var privacyValidation: PrivacyValidation { .enabled(denylistDescriptors: [DenylistDescriptor(value: "forbidden")]) }
}

/// Everything that happens, in order. The queue of the session writes, the main thread reads.
final class Collector: EventProcessorType {
	private let lock = NSLock()
	private func locked<T>(_ body: () -> T) -> T {
		lock.lock()
		defer { lock.unlock() }
		return body()
	}
	private var log: [String] = [], jsons: [[String: Any]] = []
	func add(_ entry: String, _ json: [String: Any]? = nil) {
		locked {
			log.append(entry)
			if let json { jsons.append(json) }
		}
	}
	/// What happened since the last call. Waits for as many entries as are expected; if there is nothing to expect, for a moment.
	func take(_ expected: Int) -> [String] {
		let end = Date(timeIntervalSinceNow: expected == 0 ? 0.3 : 10)
		while Date() < end, locked({ expected == 0 || log.count < expected }) { RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.02)) }
		if expected > 0 { RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.05)) } // for more than was expected
		return locked { defer { log = [] }; return log }
	}
	var json: [String: Any] { locked { jsons.last ?? [:] } }
	func didStartSession(_ session: Session) { add("start") }
	func didUpdateSession(_ session: Session) { add("update") }
	func didUpdateSession(_ session: Session, submitEventQueues: Bool) { add("update \(submitEventQueues)") }
	func didEndSession(_ session: Session, endDate: Date) { add("end") }
	func didEnterGroup(_ group: Group) { add("enter") }
	func didLeaveGroup(_ group: Group) { add("leave") }
	func resumeBackgroundProcessing(forIdentifier: String, completion: @escaping () -> Void) -> Bool { false }
	func process<Event: EventType>(processEvent: ProcessEvent<Event>) {
		let data = try? processEvent.json.toData(options: [])
		add(processEvent.name, data.flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] } ?? [:])
	}
	func part(_ key: String) -> [String: Any] { json[key] as? [String: Any] ?? [:] }
	func number(_ key: String, _ name: String) -> Double { (part(key)[name] as? NSNumber)?.doubleValue ?? -1 }
}

func make(_ options: SessionManager.Options, _ consent: TrackingConsent?) -> (AppSessionManager, SessionManager, Collector) {
	let app = AppSessionManager(
		trackingConsent: consent, crashDetector: CrashDetector.shared,
		summaryEventConfiguration: .disabled, userDataConfiguration: nil, diagnosticsConsentProvider: .custom { .disallowed })
	let manager = app.createSessionManager(with: SessionManagerConfiguration(
		options: options, flushProcessor: FlushProcessor(flushEvents: [.didEndSession], flushInterval: 60),
		timestampConfigurationProvider: TimestampJitter.disabled, privacyValidationProvider: Privacy(),
		diagnosticsConsentProvider: .custom { .disallowed }, timeDurationGranularity: .seconds))
	let collector = Collector()
	manager.processorManager.add(eventProcessor: collector)
	return (app, manager, collector)
}
/// By the name of the case: the values that belong to it are not known, so macOS has another symbol for it.
func failed<Event>(_ result: EventSubmitResult<Event>) -> Bool { Mirror(reflecting: result).children.first?.label != "success" }

func strict() {
	let (app, manager, collector) = make([], nil)
	func send<Event: EventType>(_ type: Event.Type) {
		manager.tracker.submit(type, onlyIfTimed: false) { collector.add(failed($0) ? "failed" : "sent") }
	}
	send(Plain.self)
	var got = collector.take(1)
	check(got == ["failed"], "strict: an event without a session fails", got)
	manager.start(for: .userEvents, identifier: "s", startDate: Date())
	send(Read.self)
	send(NeedsConsent.self)
	got = collector.take(4)
	check(got == ["start", "failed", "NeedsConsent", "sent"], "strict: an event without its data fails, one that nobody has to be asked about does not", got)
	manager.endSync()
	got = collector.take(1)
	check(got == ["end"], "the end, at once", got)
	manager.start(for: .userEvents, identifier: "s", startDate: Date())
	app.appSessionDidTerminate(timeout: 2)
	got = collector.take(2)
	check(got == ["start", "end"], "the end of the application", got)
}

func lenient() {
	// Consent is remembered. On macOS that is for all groups if the program is not signed, so a second run fails there.
	let group = "org.darlinghq.test." + UUID().uuidString, consent = TrackingConsent(keychainAccessGroup: group, initialPermission: false)
	let (app, manager, collector) = make([.gracefulNoSessionEventSubmission, .gracefulEventCreation], consent)
	let tracker = manager.tracker.chain(name: "child", identifier: "id7")
	func send<Event: EventType>(_ type: Event.Type, onlyIfTimed: Bool = false) { tracker.submit(type, onlyIfTimed: onlyIfTimed, completion: nil) }
	func push(_ title: String, _ traits: [DataEventTrait] = [], to tracker: Tracker) {
		tracker.push(data: Article(title: title, when: Date(timeIntervalSince1970: 1_700_002_000)), traits: traits, file: "", line: 0)
	}
	func title() -> String? {
		send(Read.self)
		_ = collector.take(1)
		return collector.part("articleData")["title"] as? String
	}

	// Sessions
	let first = tracker.onSessionChange { _, _ in collector.add("change") }
	tracker.ifSession { _ in collector.add("if") }
	tracker.whenSession { _ in collector.add("when") }
	let second = tracker.onSessionChange { _, _ in collector.add("second") }
	send(Plain.self)
	var got = collector.take(0)
	check(got == [], "nothing happens without a session", got)
	app.startAppSession(shouldCorrelateSceneSessions: true)
	manager.start(for: .userEvents, identifier: "s1", startDate: Date())
	got = collector.take(7)
	check(got.count == 7 && got[2] == "start" && got[3...] == ["change", "when", "second", "Plain"], "the order at the start of a session", got)
	check(got.prefix(2).sorted() == ["change", "second"], "observers before the start", got)
	second.dispose(on: manager)
	manager.start(for: .userEvents, identifier: "s2", startDate: Date())
	got = collector.take(0)
	check(got == [], "a session does not end the one before it", got)

	// Data
	send(Plain.self)
	_ = collector.take(1)
	check(collector.json.isEmpty, "an event without data is empty")
	send(Read.self)
	_ = collector.take(1)
	check(collector.json.keys.sorted() == ["eventData"], "an event goes out without the data that nobody has")
	let data = collector.part("eventData")
	check(data["sessionID"] as? String == "s1", "the session")
	check(data["eventPath"] as? String == "/root/child", "the path of the tracker", (data["eventPath"] as? String)?.count ?? -1)
	check(UUID(uuidString: data["eventID"] as? String ?? "") != nil && UUID(uuidString: data["appSessionID"] as? String ?? "") != nil, "the identifiers")
	check(collector.number("eventData", "eventTimestamp").truncatingRemainder(dividingBy: 3_600_000) == 0, "a time on the hour")
	push("a forbidden word", to: tracker)
	check(title() == "a forbidden word", "the denylist leaves the data alone")
	// 1_700_002_000 is 46 minutes and 40 seconds after the hour.
	check(collector.number("articleData", "when") == 1_700_002_800_000, "dates are rounded to the nearest hour", collector.number("articleData", "when"))
	push("once", [.onlyOnce], to: tracker)
	let once = title()
	check(once == "once" && title() == "a forbidden word", "data for one event")
	push("last", to: tracker)
	check(title() == "last", "the last data counts")
	push("parent", to: manager.tracker)
	check(title() == "last", "data of the tracker comes before data of its parent")
	tracker.clearStack(of: Article.self, includeParentTrackers: false)
	check(title() == "parent", "data of the parent")
	tracker.clearStack(of: Article.self, includeParentTrackers: true)
	check(title() == nil, "cleared")

	// Consent and sampling
	check(Tracked.requiresTrackingConsent && !Tracked.requiresDiagnosticsConsent && EventData.requiresTrackingConsent, "data asks for consent to tracking by itself")
	tracker.push(data: Tracked(word: "a"), traits: [], file: "", line: 0)
	tracker.push(data: Diagnostic(word: "b"), traits: [], file: "", line: 0)
	send(Extra.self)
	_ = collector.take(1)
	check(collector.json.keys.sorted() == ["trackedData"], "data without consent to diagnostics is left out")
	send(NeedsConsent.self)
	send(Unlikely.self)
	got = collector.take(1)
	check(got == ["Unlikely"], "an event needs consent to tracking, and no luck", got)
	_ = TrackingConsent(keychainAccessGroup: group, initialPermission: true)
	send(NeedsConsent.self)
	check(collector.take(0) == [], "only the first permission counts")
	consent.allow()
	send(NeedsConsent.self)
	got = collector.take(1)
	check(got == ["NeedsConsent"], "allowed", got)

	// Time
	send(Timed.self, onlyIfTimed: true)
	check(collector.take(0) == [], "not timed")
	tracker.time(Timed.self, submitAndRestartWithSession: false)
	tracker.time(Exact.self, submitAndRestartWithSession: false)
	RunLoop.current.run(until: Date(timeIntervalSinceNow: 1.2))
	tracker.time(Timed.self, submitAndRestartWithSession: false)
	send(Exact.self, onlyIfTimed: true)
	send(Timed.self, onlyIfTimed: true)
	got = collector.take(2)
	check(got == ["Exact", "Timed"], "timed", got)
	let seconds = collector.number("timedData", "duration")
	check(seconds >= 1000 && seconds.truncatingRemainder(dividingBy: 1000) == 0, "a duration in whole seconds, from the first start", seconds)
	send(Timed.self, onlyIfTimed: true)
	check(collector.take(0) == [], "timed only once")
	tracker.time(Exact.self, submitAndRestartWithSession: false)
	RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.2))
	send(Exact.self, onlyIfTimed: true)
	_ = collector.take(1)
	let exact = collector.number("timedData", "duration")
	check(exact > 0 && exact.truncatingRemainder(dividingBy: 1000) != 0, "a duration in milliseconds", exact)

	// Delays, groups, the end
	for (parent, name) in [(tracker, "own data"), (manager.tracker, "data of its parent")] {
		tracker.transaction { $0.delayedSubmit(Read.self, onlyIfTimed: false, awaiting: [Article.self], completion: nil) }
		let before = collector.take(0)
		push("late", to: parent)
		got = collector.take(1)
		check(before == [] && got == ["Read"], "an event waits for \(name)", got)
		if parent === tracker { tracker.clearStack(of: Article.self, includeParentTrackers: true) }
	}
	manager.push(SessionData(key: "k", data: Article(title: "s", when: Date())), traits: [], file: "", line: 0)
	got = collector.take(2)
	check(got == ["update", "update false"], "data of the session", got)
	first.dispose(on: tracker)
	tracker.time(Timed.self, submitAndRestartWithSession: true)
	tracker.enterGroup(groupName: "g", contentType: nil)
	manager.end(endDate: Date()) { collector.add("done") }
	got = collector.take(8)
	check(got.filter { $0 != "second" } == ["enter", "Timed", "change", "end", "change", "done"], "the end of a session", got)
	manager.endSync()
	check(collector.take(0) == [], "a session ends once")
	manager.start(for: .userEvents, identifier: "s3", startDate: Date())
	send(Timed.self, onlyIfTimed: true)
	got = collector.take(6)
	check(got.filter { $0 != "second" } == ["change", "start", "change", "Timed"], "timed again with the next session", got)
	check(title() == "late", "the data outlives the session")
	withExtendedLifetime(app) {}
}

setvbuf(stdout, nil, _IOLBF, 0)
strict()
lenient()
print(failures == 0 ? "PASS" : "FAILED: \(failures)")
exit(failures == 0 ? 0 : 1)
