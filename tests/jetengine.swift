// JetEngine: the object graph, Promise and OpaqueMetatype. Exits 0 when every check passes. With the argument
// "missing" it asks for a type that nothing registered, which must stop the program with the type's name.
// Build against Darling's module, as the framework is built: swiftc -I <dir of JetEngine.swiftmodule> jetengine.swift
// Build against Darling's module: swiftc -I <dir of JetEngine.swiftmodule> -L <dir of the library> -lJetEngine jetengine.swift
import Darwin
import Dispatch
import Foundation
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
	exit(1)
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
check(BaseObjectGraph(second).inject(Int.self) == 2 && BaseObjectGraph(second).name == "empty", "copy")
let listed = BaseObjectGraph(name: "listed", Dependency(satisfying: Int.self, with: 1), Dependency(satisfying: Int.self, with: 3))
check(listed.inject(Int.self) == 3, "init with dependencies")
listed.name = "renamed"
check(listed.name == "renamed", "name can be set")
check(BaseObjectGraph.current.optional(Int.self) == nil, "current is empty")
check(BaseObjectGraph.current === BaseObjectGraph.current, "current is one graph")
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
promise.always(on: queue) { log.append($0 === promise ? "always" : "always on another promise") }
queue.sync {}
check(log.isEmpty, "nothing runs before the result")
queue.suspend()
promise.resolve(4)
check(log.isEmpty, "a callback runs on its scheduler")
queue.resume()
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

struct Now: TaskScheduler {
	func schedule(_ work: @escaping () -> Void) { work() }
}
log = []
let ordered = Promise<Int>()
ordered.then(perform: { _ in
	log.append("first")
	ordered.then(perform: { _ in log.append("added meanwhile") }, orCatchError: { _ in }, on: Now())
}, orCatchError: { _ in }, on: Now())
ordered.then(perform: { _ in log.append("second") }, orCatchError: { _ in }, on: Now())
ordered.resolve(1)
check(log == ["first", "second", "added meanwhile"], "callbacks keep the order of registration")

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
let observed = PreferenceKey<Int>("jetEngineTestObserved")
let token = NotificationCenter.default.addObserver(forName: NSNotification.Name(rawValue: "NSUserDefaultsDidChangeNotification"), object: nil, queue: nil) { _ in
	_ = preferences[observed]
}
let written = DispatchSemaphore(value: 0)
DispatchQueue.global().async { preferences[observed] = 1; preferences[observed] = nil; written.signal() }
let answered = written.wait(timeout: .now() + 10) == .success
check(answered, "an observer of the defaults can read a preference")
if !answered { exit(1) }
NotificationCenter.default.removeObserver(token)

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
queue.sync {}
check(sink!.got == [1] && kept.got == [1], "post reaches observers")
event.removeObserver(removed)
event.post(2)
queue.sync {}
check(sink!.got == [1, 2] && kept.got == [1], "removeObserver")
weak var gone = sink
sink = nil
event.post(3)
queue.sync {}
check(gone == nil, "the event does not retain the target")
check(SyncEvent<Int>.defaultScheduler as AnyObject === DispatchQueue.main, "default scheduler")

let onQueue = DispatchSpecificKey<Bool>()
queue.setSpecific(key: onQueue, value: true)
let turns = SyncEvent<Int>()
var order: [String] = []
var doomed: EventSubscription<Int>?
_ = turns.observe(on: queue) { _ in
	order.append(DispatchQueue.getSpecific(key: onQueue) == true ? "first" : "first elsewhere")
	if let doomed = doomed { turns.removeObserver(doomed) }
}
doomed = turns.observe(on: queue) { _ in order.append("removed one") }
turns.post(1)
queue.sync {}
check(order == ["first"], "on its scheduler, and not after removal")
var atOnce = 0
_ = turns.observe(on: DispatchQueue.main) { _ in atOnce += 1 }
turns.post(2)
check(atOnce == 1, "a post on the main thread reaches the main queue before it returns")
queue.sync {}

final class Held {}
let quiet = SyncEvent<Int>()
weak var held: Held?
do {
	let holding = Held()
	held = holding
	_ = quiet.addObserver(on: queue, target: Sink(), method: { sink in _ = holding; return sink.take })
}
quiet.post(3)
queue.sync {}
check(held == nil, "the entry of a target that is gone is dropped")

// State.
struct Counter: Stateful {
	var count = 0
}
let store = TransientStateStore<String>(isConcurrent: true)
let path = StatePath(component: "counter")
let writable = WritableStateLens<Counter>(contentsOf: path, in: store)
let readable = StateLens(writable)
check(readable.currentValue == Counter(), "a missing state is a new one")
do { try writable.updateValue { $0.count += 2 } } catch { check(false, "updateValue threw") }
check(readable.currentValue.count == 2 && writable.currentValue.count == 2, "updateValue")
do {
	try writable.updateValue { $0.count = 9; throw Boom(number: 3) }
	check(false, "updateValue did not throw")
} catch {
	check(readable.currentValue.count == 2, "a failed update changes nothing")
}
var nestedRefused = false
do {
	try writable.updateValue { outer in
		try writable.updateValue { $0.count += 10 }
		outer.count += 1
	}
} catch { nestedRefused = true }
check(nestedRefused && readable.currentValue.count == 12, "a nested change is not undone")
try? writable.updateValue { _ in try writable.updateValue { $0.count = 2 } }
let unnamed = WritableStateLens<Never>(contentsOf: path, in: store)
check(WritableStateLens<Counter>(unnamed).currentValue.count == 2, "a lens of Never names the place")
let readOnlyUnnamed = StateLens<Never>(contentsOf: path, in: store)
check(StateLens<Counter>(readOnlyUnnamed).currentValue.count == 2 && StateLens<Counter>(unnamed).currentValue.count == 2, "read lenses from Never")
check((try? store.performTransaction { 5 }) == 5, "performTransaction returns the result")
store.removeState(at: path, recursively: true)
check(readable.currentValue.count == 0, "removeState")
do { try writable.updateValue { $0.count = 1 } } catch {}
store.removeAllState()
check(readable.currentValue.count == 0, "removeAllState")
check(NilState() == NilState(), "NilState")
let lens = ReadOnlyLens("text")
check(lens.value == "text" && lens.count == 4 && lens == ReadOnlyLens("text"), "ReadOnlyLens")
let items: Set<DiffableLens<Int>> = [DiffableLens(value: 1, id: "a"), DiffableLens(value: 2, id: "a"), DiffableLens(value: 1, id: "b")]
check(items.count == 2, "DiffableLens is told apart by its identifier")
struct Stamped: Stateful {
	var stamp = UUID()
	var count = 0
}
struct Undefined: Stateful {
	var ratio = Double.nan
	var count = 0
}
struct Tagged: Stateful {
	var id = 0
	var note = ""
	static func == (left: Tagged, right: Tagged) -> Bool { left.id == right.id }
}
let stamped = WritableStateLens<Stamped>(contentsOf: StatePath(component: "stamped"), in: store)
do {
	try stamped.updateValue { $0.count = 1 }
	check(stamped.currentValue.count == 1, "a state that starts different each time")
} catch { check(false, "a state that starts different each time") }
let undefined = WritableStateLens<Undefined>(contentsOf: StatePath(component: "undefined"), in: store)
do {
	try undefined.updateValue { $0.count = 1 }
	try undefined.updateValue { $0.count += 1 }
	check(undefined.currentValue.count == 2, "a state with NaN")
} catch { check(false, "a state with NaN") }
let tagged = WritableStateLens<Tagged>(contentsOf: StatePath(component: "tagged"), in: store)
var taggedRefused = false
do {
	try tagged.updateValue { _ in try tagged.updateValue { $0.note = "inner" } }
} catch { taggedRefused = true }
check(taggedRefused && tagged.currentValue.note == "inner", "a nested change that == does not see is kept")

// Metrics.
struct Linter: MetricsEventLinter {}
struct Builder: MetricsFieldsBuilder {}
struct Provider: MetricsFieldsProvider {}
let recorder = InMemoryMetricsEventRecorder(historySize: 2)
var recorded = 0
_ = recorder.onEventRecorded.observe(on: queue) { _ in recorded += 1 }
let pipeline = MetricsPipeline(builderType: Builder.self, aggregator: MetricsFieldsAggregator(), linter: Linter(), recorder: recorder)
let property = MetricsFieldsContext.Property<String>(name: "who")
var context = MetricsFieldsContext()
let other = context.addingValue("them", forProperty: property)
context.addValue("us", forProperty: property)
var processed: [String] = []
for (number, used) in [(1, context), (2, other), (3, context)] {
	pipeline.process(MetricsData(fields: ["n": number]), using: used).then(
		perform: { processed.append("\($0.fields["n"] ?? 0) \($0.fields["who"] ?? "")") }, orCatchError: { _ in }, on: queue)
}
queue.sync {}
check(processed == ["1 us", "2 them", "3 us"], "an event has the data and the context")
check(recorder.eventsSnapshot.map { $0.event.fields["n"] as? Int } == [2, 3], "the recorder keeps the newest")
check(recorded == 3, "onEventRecorded")
pipeline.aggregator.addOptInProvider(Provider(), forRequest: .pageFields)
check(MetricsFieldInclusionRequest.pageFields == MetricsFieldInclusionRequest.pageFields, "inclusion requests compare")
let excluded: Set<MetricsFieldExclusionRequest> = [MetricsFieldExclusionRequest(name: "a"), MetricsFieldExclusionRequest(name: "a"), MetricsFieldExclusionRequest(name: "b")]
check(excluded.count == 2, "exclusion requests are told apart by name")
var late: EventSubscription<InMemoryMetricsEventRecorder.Record>?
var removedRan = false
let again = InMemoryMetricsEventRecorder(historySize: 1)
_ = again.onEventRecorded.observe(on: queue) { _ in if let late = late { again.onEventRecorded.removeObserver(late) } }
late = again.onEventRecorded.observe(on: queue) { _ in removedRan = true }
pipeline.process(MetricsData(fields: [:]), using: context).then(perform: { again.record($0, topic: nil) }, orCatchError: { _ in }, on: queue)
queue.sync {}
queue.sync {}
check(!removedRan, "AsyncEvent does not call an observer removed during a post")

import Foundation
// Pages and impressions.
let identity = ImpressionMetrics.ID(element: "e", parent: nil, index: 2)
let impression = ImpressionMetrics(id: identity, fields: ["k": 1])
check(impression.id.element == "e" && impression.id.parent == nil && impression.id.index == 2 && impression.fields["k"] as? Int == 1, "impression metrics")
struct Page: PageModel, ViewModel {
	var pageMetrics: PageMetrics { PageMetrics(pageFields: ["p": "q"]) }
	var impressionMetrics: ImpressionMetrics? { impression }
}
let page: PageModel = Page(), model: ViewModel = Page()
check(page.pageMetrics.pageFields?["p"] as? String == "q" && model.impressionMetrics?.id.index == 2, "models answer")
let tracker: ImpressionsTracker = BasicImpressionsTracker(threshold: 0.5)
check(tracker === tracker, "impressions tracker")
_ = ActionMetrics.notInstrumented
PageRenderEvent.willPerformAction()
PageRenderMetricsPresenter.enableExtendedLaunchSupport()
check(PageRenderMetricsPresenter.pageEndNotification.rawValue.isEmpty == false, "page end notification")

// Actions.
struct Buy: ActionModel { let item: String }
struct Unknown: ActionModel {}
struct Buyer: ActionImplementation {
	func perform(_ action: Buy, asPartOf graph: BaseObjectGraph) -> Promise<ActionOutcome> {
		log.append("\(action.item) in \(graph.name)")
		return Promise(value: .performed)
	}
}
var dispatcher = ActionDispatcher<BaseObjectGraph>()
dispatcher.add(Buyer())
log = []
var outcomes: [ActionOutcome] = []
for action: ActionModel in [Buy(item: "hat"), Unknown()] {
	dispatcher.perform(action, withMetrics: .notProcessed, asPartOf: empty).then(
		perform: { outcomes.append($0) }, orCatchError: { _ in }, on: queue)
}
queue.sync {}
check(log == ["hat in empty"], "the added implementation runs")
check(outcomes == [.performed, .unsupported], "an action without one is unsupported")
_ = FlowActionPresentation.stackPush

// Intents, presenters and the script types: other modules conform to and name them. Apart from the intent's
// return type these are checks that it compiles.
struct Lookup: IntentModel { typealias ReturnType = Int }
final class Presenter: AnyPresenter {}
func returnType<Intent: IntentModel>(of intent: Intent) -> Any.Type { Intent.ReturnType.self }
check(returnType(of: Lookup()) == Int.self, "an intent names its return type")
_ = Presenter() as AnyPresenter
check([JSStack.Prerequisite]().isEmpty && MemoryLayout<((JSIncident) -> Void)?>.size > 0, "script types can be named")
class Base: ActionModel {}
class Derived: Base {}
final class Further: Derived {}
struct BaseRunner: ActionImplementation {
	func perform(_ action: Base, asPartOf graph: BaseObjectGraph) -> Promise<ActionOutcome> {
		Promise(value: .performed)
	}
}
var inheriting = ActionDispatcher<BaseObjectGraph>()
inheriting.add(BaseRunner())
var inherited: [ActionOutcome] = []
for action: ActionModel in [Derived(), Further()] {
	inheriting.perform(action, withMetrics: .notProcessed, asPartOf: empty).then(
		perform: { inherited.append($0) }, orCatchError: { _ in }, on: queue)
}
queue.sync {}
check(inherited == [.performed, .performed], "a subclass uses its superclass's implementation")

import Foundation
import JetEngineShims
// JSON, automation, bag and account.
_ = JSONObject(wrapping: ["a": 1])
_ = AutomationSemantics.page(name: "p", id: 1).attribute(key: "k", value: nil)
_ = AutomationSemantics.shelf("s", id: 1, parentId: nil)
_ = AutomationSemantics.shelfItemSubComponent(itemKind: "k", id: nil, parentId: nil)
_ = AutomationSemantics.productPage(elementName: "e", id: nil, parentId: nil)
_ = AutomationSemantics.onboarding(elementName: "e", id: nil, parentId: nil)
_ = Bag.Profile(name: "n", version: "1")
final class NoBag: NSObject, AMSBagProtocol {}
let amsBag = NoBag()
let bag = Bag(amsBag: amsBag)
check(bag.isExpired && bag.amsBag as AnyObject === amsBag, "the bag is expired and hands out what it was given")
if case .none = ACAccountStore().activeAccount { check(true, "nobody is signed in") } else { check(false, "nobody is signed in") }

print("failures \(failures)")
exit(failures == 0 ? 0 : 1)
