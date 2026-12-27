// JetEngine: the object graph, Promise and OpaqueMetatype. Exits 0 when every check passes. With the argument
// "missing" it asks for a type that nothing registered, which must stop the program with the type's name.
// Build against Darling's module, as the framework is built: swiftc -I <dir of JetEngine.swiftmodule> jetengine.swift
// Build against Darling's module: swiftc -I <dir of JetEngine.swiftmodule> -L <dir of the library> -lJetEngine jetengine.swift
import Darwin
import Dispatch
import JetEngine

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

protocol Greeter { var word: String { get } }
struct Fixed: Greeter { let word: String }
struct Unregistered {}
struct Wanting: Injectable { typealias MemberObjectGraph = BaseObjectGraph }

let empty = BaseObjectGraph(name: "empty")
if CommandLine.arguments.contains("missing") {
	_ = empty.inject(Unregistered.self)
	print("FAIL: inject returned")
	exit(0)
}

let first = empty.adding(dependency: Dependency(satisfying: Greeter.self, with: Fixed(word: "one")))
check(empty.optional(Greeter.self) == nil, "adding leaves the graph as it was")
check(first.name == "empty", "adding keeps the name")
check(first.inject(Greeter.self).word == "one", "inject")
check(first.injectIfAvailable(Greeter.self)?.word == "one", "injectIfAvailable")
check(empty.injectIfAvailable(Greeter.self) == nil, "injectIfAvailable without a registration")
let second = first.adding(allDependencies: [Dependency(satisfying: Greeter.self, with: Fixed(word: "two")), Dependency(satisfying: Int.self, with: 2)])
check(second.inject(Greeter.self).word == "two" && second.inject(Int.self) == 2, "a later registration wins")
check(first.adding(allDependenciesOf: second).inject(Greeter.self).word == "two", "adding a graph")
check(BaseObjectGraph(second).inject(Int.self) == 2, "copy")
let listed = BaseObjectGraph(name: "listed", Dependency(satisfying: Int.self, with: 1), Dependency(satisfying: Int.self, with: 3))
check(listed.inject(Int.self) == 3, "init with dependencies")
listed.name = "renamed"
check(listed.name == "renamed", "name can be set")
check(BaseObjectGraph.current.optional(Int.self) == nil, "current is empty")
check(JetEngine.inject(Int.self, from: second) == 2, "inject from a graph")
let wanting = second.adding(dependency: Dependency(satisfying: Wanting.self, with: Wanting()))
_ = JetEngine.inject(Wanting.self, from: wanting)
check(true, "inject an Injectable")

check(OpaqueMetatype(of: 1) == OpaqueMetatype(Int.self), "same type is equal")
check(OpaqueMetatype(Int.self) != OpaqueMetatype(String.self), "other type is not equal")
check(Set([OpaqueMetatype(Int.self), OpaqueMetatype(of: 2), OpaqueMetatype(of: "")]).count == 2, "hashing")
check(OpaqueMetatype(Int.self).description == "Int", "description")

struct Boom: Error { let number: Int }
let queue = DispatchQueue(label: "test")
var log: [String] = []
let promise = Promise<Int>()
promise.then(perform: { log.append("value \($0)") }, orCatchError: { _ in log.append("error") }, on: queue)
promise.always(on: queue) { _ in log.append("always") }
queue.sync {}
check(log.isEmpty, "nothing runs before the result")
promise.resolve(4)
promise.resolve(5)
promise.reject(Boom(number: 1))
promise.then(perform: { log.append("late \($0)") }, orCatchError: { _ in log.append("error") }, on: queue)
queue.sync {}
check(log == ["value 4", "always", "late 4"], "first result wins, callbacks run once and in order")
log = []
let failed = Promise<Int>()
failed.then(perform: { _ in log.append("value") }, orCatchError: { log.append("error \(($0 as? Boom)?.number ?? 0)") }, on: queue)
failed.reject(Boom(number: 7))
failed.resolve(1)
Promise(value: 8).then(perform: { log.append("made \($0)") }, orCatchError: { _ in }, on: queue)
Promise<Int>(error: Boom(number: 9)).then(perform: { _ in }, orCatchError: { log.append("made \(($0 as? Boom)?.number ?? 0)") }, on: queue)
queue.sync {}
check(log == ["error 7", "made 8", "made 9"], "rejection and ready-made promises")

weak var dropped: Promise<Int>?
do {
	let unsettled = Promise<Int>()
	unsettled.always(on: queue) { _ in }
	dropped = unsettled
}
check(dropped == nil, "an unsettled promise with a callback is freed")

let group = DispatchGroup()
let shared = Promise<Int>()
var delivered = 0
for _ in 0..<200 {
	group.enter()
	DispatchQueue.global().async {
		shared.always(on: queue) { _ in delivered += 1; group.leave() }
	}
}
DispatchQueue.global().async { shared.resolve(1) }
check(group.wait(timeout: .now() + 10) == .success && queue.sync { delivered } == 200, "callbacks added while resolving")

// The apps' names of the two aliased functions are the same code as ours.
let image = dlopen(nil, RTLD_NOW)
for (ours, theirs) in [("$s9JetEngine15BaseObjectGraphC6injectyxxmlF", "$s9JetEngine15BaseObjectGraphC01_aB8_SwiftUIE6injectyxxmlF"),
	("$s9JetEngine15BaseObjectGraphC17injectIfAvailableyxSgxmlF", "$s9JetEngine15BaseObjectGraphC01_aB8_SwiftUIE17injectIfAvailableyxSgxmlF")] {
	let a = dlsym(image, ours), b = dlsym(image, theirs)
	check(a != nil && a == b, "alias \(theirs)")
}

// Logging.
final class Lines: Logger {
	var lines: [String] = []
	func write(_ message: LogMessage, level: String) { lines.append("\(level): \(message)") }
}
let lines = Lines()
let secret = "s3cret"
let logger: Logger = CompoundLogger(loggers: [lines, ReplayLogger()])
logger.debug("a \(safe: 5) \(safe: nil) \(sensitive: secret)")
logger.info("b", LogMessage.safe("x"))
logger.warning(LogMessage.sensitive(secret))
logger.error(LogMessage.traceableSensitive(secret), LogMessage.traceableSensitive(secret), LogMessage.traceableSensitive("other"))
check(Array(lines.lines.prefix(4)) == ["debug: a 5 nil <private>", "info: b", "info: x", "warning: <private>"], "levels and redaction")
check(lines.lines.count == 7 && lines.lines[4] == lines.lines[5] && lines.lines[4] != lines.lines[6], "traceable values match")
check(!lines.lines.joined().contains(secret), "no sensitive value in a line")
check(LogMessage.identity(lines).description.hasPrefix("<Lines 0x"), "identity")
OSLogger(subsystem: OSLogger.Subsystem(rawValue: "org.darlinghq.test"), category: "c").error("SY oslogger line")

// Preferences.
let preferences: Preferences = LocalPreferences.currentApplication
let number = PreferenceKey<Int>("org.darlinghq.test.number")
let object = PreferenceKey<AnyObject>("org.darlinghq.test.object")
let scope = PreferenceKey<Preferences>("org.darlinghq.test.group")
preferences[number] = 3
check(preferences[number] == 3 && number.lookupName == "org.darlinghq.test.number", "preference set and read")
check(preferences[scope][number] == nil, "a group has its own names")
preferences[scope][number] = 4
check(preferences[scope][number] == 4 && preferences[number] == 3, "group value")
preferences[object] = lines
check(preferences[object] === lines, "a value that is not a property list")
preferences[object] = nil
check(preferences[object] == nil, "nil removes")
preferences.removeValue(forKey: number)
preferences[scope].removeValue(forKey: number)
LocalPreferences.currentApplication.removeValue(forKey: scope)
check(preferences[number] == nil && preferences[scope][number] == nil, "removeValue")

// Events.
final class Sink {
	var got: [Int] = []
	func take(_ value: Int) { got.append(value) }
}
let event = SyncEvent<Int>()
var sink: Sink? = Sink()
let kept = Sink()
_ = event.addObserver(on: queue, target: sink!, method: Sink.take)
let removed = event.addObserver(on: queue, target: kept, method: Sink.take)
event.post(1)
check(sink!.got == [1] && kept.got == [1], "post reaches observers at once")
event.removeObserver(removed)
event.post(2)
check(sink!.got == [1, 2] && kept.got == [1], "removeObserver")
weak var gone = sink
sink = nil
event.post(3)
check(gone == nil, "the event does not retain the target")
check(SyncEvent<Int>.defaultScheduler as AnyObject === DispatchQueue.main, "default scheduler")

print("failures \(failures)")
exit(failures == 0 ? 0 : 1)
