// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the dependency injection of TeaFoundation. The framework has no public documentation, so this
// checks what Darling decided.

import Dispatch
import Foundation
import TeaFoundation

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

final class Engine {}

final class Car {
	let engine: Engine
	var owner: Driver?
	var name = ""

	init(engine: Engine) {
		self.engine = engine
	}
}

final class Driver {
	let car: Car

	init(car: Car) {
		self.car = car
	}
}

final class Garage: AssemblyType {
	var made = 0
	var resolved = 0
	var lazyRuns = 0

	func load(in container: ProxyContainer) {
		container.public.register(Engine.self, name: nil) { _ in Engine() }.inScope(.containerSingleton)
		container.public.register(Car.self, name: nil) { resolver in
			self.made += 1
			return Car(engine: resolver.resolve(Engine.self)!)
		}.thenConfigure { car, resolver in
			car.name = resolver.resolve(String.self, name: "car") ?? ""
		}
		container.private.register(String.self, name: "car") { _ in "kit" }.whenTesting(.automation) { _ in "test" }
		container.private.register(Driver.self, name: nil) { resolver in Driver(car: resolver.resolve(Car.self)!) }
			.inScope(.singleton)
			.thenConfigure { driver, _ in driver.car.owner = driver }
		container.callback.whenResolving(Car.self, scope: .any) { _, _ in self.resolved += 1 }
		container.public.lazy { registrations in
			self.lazyRuns += 1
			registrations.register(Int.self, name: nil) { _ in 7 }
		}
	}
}

let garage = Garage()
let pool = SingletonPool()
let container = Container(assemblies: [garage], pool: pool)
let resolver = container.resolver

let first = resolver.resolve(Car.self)!
let second = resolver.resolve(Car.self)!
expect(first !== second, "without a scope each resolve is new")
expect(first.engine === second.engine, "one object for each container")
expect(first.name == "kit", "thenConfigure")
expect(garage.made == 2 && garage.resolved == 2, "whenResolving")
expect(garage.lazyRuns == 0 || garage.lazyRuns == 1, "lazy")
expect(resolver.resolve(Int.self) == 7 && garage.lazyRuns == 1, "lazy registrations are made once")

let other = Container(assemblies: [garage], pool: pool)
expect(other.resolver.resolve(Engine.self)! !== first.engine, "a container has its own objects")
expect(other.resolver.resolve(Driver.self)! === resolver.resolve(Driver.self)!, "a pool shares its singletons")

let testing = Container(assemblies: [garage], environment: .testing(.automation))
expect(testing.resolver.resolve(Car.self)!.name == "test", "whenTesting")
expect(Container.Environment.testing(.performance).description == "testing(performance)", "description")

// The context replaces a registration while this object is resolved, and no longer.
let spare = Engine()
let special = resolver.resolve(Car.self, with: { context in
	context.use("borrowed", for: String.self, name: "car")
})!
expect(special.name == "borrowed", "context value")
expect(resolver.resolve(Car.self)!.name == "kit", "context is over")
expect(resolver.resolve(Car.self, with: { $0.useWeak(spare, for: Engine.self) })!.engine === spare, "weak context value")

expect(resolver.resolve(Double.self) == nil, "nothing registered")
expect(ObservableResolver(resolver).resolve(Engine.self) === first.engine, "observable resolver")
expect(resolver.resolve(StartupTaskManager.self) === resolver.resolve(StartupTaskManager.self)!, "framework registrations")
expect(resolver.resolve(SceneStateManagerType.self) != nil, "scene state manager")

// Many threads ask for a singleton that does not exist yet.
final class Slow {}
final class Count: AssemblyType {
	var made = 0

	func load(in container: ProxyContainer) {
		container.public.register(Slow.self, name: nil) { _ in
			self.made += 1
			usleep(1000)
			return Slow()
		}.inScope(.containerSingleton)
	}
}

let count = Count()
let shared = Container(assemblies: [count]).resolver
let lock = NSLock()
var seen: Set<ObjectIdentifier> = []
DispatchQueue.concurrentPerform(iterations: 64) { _ in
	let object = shared.resolve(Slow.self)!
	lock.lock()
	seen.insert(ObjectIdentifier(object))
	lock.unlock()
}
expect(count.made == 1 && seen.count == 1, "one singleton for all threads")

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
