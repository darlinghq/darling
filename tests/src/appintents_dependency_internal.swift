// Copyright (C) 2026 Darling Developers
//
// AppIntents: reading registered dependencies. For Darling only: macOS reads them only in intents that its own
// machinery runs, so this stops there. No display needed.
import AppIntents
import Foundation

final class Store: Sendable {
	let name: String
	init(_ name: String) { self.name = name }
}

struct Settings: Sendable { let limit: Int }
struct Index: Sendable { let count: Int }

struct ReadStore: AppIntent {
	static var title: LocalizedStringResource = "Read Store"
	@AppDependency var store: Store
	func perform() async throws -> some IntentResult & ReturnsValue<String> { .result(value: store.name) }
}

var failures = 0
func check(_ ok: Bool, _ what: String) {
	print("\(ok ? "PASS" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}
setvbuf(stdout, nil, _IONBF, 0)

// Run again with an argument, this reads an optional in a process of its own, as a read that fails stops it.
if CommandLine.arguments.count > 1 {
	if CommandLine.arguments[1] == "registered" {
		AppDependencyManager.shared.add(dependency: Store?.none)
	}
	exit(AppDependency<Store?>().wrappedValue == nil ? 0 : 1)
}

// The wait status of this program run with the argument.
func child(_ argument: String) -> Int32 {
	let arguments = [CommandLine.arguments[0], argument]
	let environment = ProcessInfo.processInfo.environment.map { "\($0.key)=\($0.value)" }
	var pid = pid_t()
	var status: Int32 = -1
	if posix_spawn(&pid, arguments[0], nil, nil, arguments.map { strdup($0) } + [nil],
	               environment.map { strdup($0) } + [nil]) == 0 {
		waitpid(pid, &status, 0)
	}
	return status
}
check(child("registered") == 0, "a registered optional that is nil")
let stopped = child("unregistered")
check(stopped > 0 && stopped & 0x7f != 0, "an unregistered optional stops the program")

let shared = AppDependencyManager.shared
var made = 0
func make(_ name: String) -> Store {
	made += 1
	return Store(name)
}

func registered() {
	shared.add(dependency: make("main"))
	shared.add(key: "other", dependency: make("other"))
	let settings: @Sendable () throws -> Settings = { Settings(limit: 7) }
	shared.add(dependency: settings)
	shared.add(dependency: { () async throws -> Index in Index(count: 5) })

	@AppDependency var main: Store
	@AppDependency(key: "other") var other: Store
	@AppDependency var limits: Settings
	@AppDependency var index: Index
	check(main.name == "main" && other.name == "other", "found by type and key")
	check(main === AppDependency<Store>().wrappedValue && made == 2, "each is made once")
	check(limits.limit == 7, "what a function that can throw makes")
	check(index.count == 5, "what an asynchronous function makes")

	main = Store("set")
	check(AppDependency<Store>().wrappedValue.name == "main", "setting does not change what is registered")

	shared.add(dependency: make("later"))
	check(AppDependency<Store>().wrappedValue.name == "later", "a later registration replaces the earlier one")

	let own = AppDependencyManager()
	own.add(dependency: Store("own"))
	check(AppDependency<Store>(manager: own).wrappedValue.name == "own", "a manager of its own")
}
registered()

let group = DispatchGroup()
let slow = AppDependencyManager()
var slowMade = 0
slow.add(dependency: { () -> Store in
	slowMade += 1
	usleep(100_000)
	return Store("slow")
}())
for _ in 0..<8 {
	DispatchQueue.global().async(group: group) { _ = AppDependency<Store>(manager: slow).wrappedValue }
}
group.wait()
check(slowMade == 1, "made once for readers on several threads")

let done = DispatchSemaphore(value: 0)
Task.detached {
	do {
		check(try await ReadStore().perform().value == "later", "a dependency of an intent")
	} catch {
		check(false, "performing")
	}
	done.signal()
}
done.wait()

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
