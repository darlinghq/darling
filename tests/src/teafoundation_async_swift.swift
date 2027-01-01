// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the promises and queue helpers of TeaFoundation. The framework has no public documentation, so
// this checks what Darling decided.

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

/// Turns the main run loop until the condition holds, for at most 5 seconds.
func wait(_ what: String, _ condition: () -> Bool) {
	let end = Date(timeIntervalSinceNow: 5)
	while !condition() && Date() < end {
		RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
	}
	expect(condition(), what)
}

struct Broken: Error {}

// A promise fulfilled before then(), and one fulfilled after it, on the main queue.
var early = 0, late = 0
var onMain = false
Promise(value: 1).then { early = $0; onMain = Thread.isMainThread }
var fulfill: ((Int) -> ())?
var reject: ((Error) -> ())?
let pending = Promise<Int>(resolver: { fulfill = $0; reject = $1 })
pending.then { $0 * 2 }.then { late = $0 }
expect(early == 0, "not before the main queue turns")
DispatchQueue.global().async {
	fulfill!(21)
	reject!(Broken())
}
wait("then") { early == 1 && late == 42 }
expect(onMain, "main queue by default")

// Errors pass down the chain.
var caught = false, always = false, ran = false, recovered = 0
let failed = firstly { () throws -> Promise<Int> in throw Broken() }
failed.then(on: zalgo) { _ in ran = true }.error(on: zalgo) { _ in caught = true }.always(on: zalgo) { always = true }
failed.recover(on: zalgo) { _ in Promise(value: 3) }.then(on: zalgo) { recovered = $0 }
expect(caught && always && !ran && recovered == 3, "error, always, recover")

var all: [Int] = []
var pair = ""
when(on: zalgo, pending, Promise(value: 4)).then(on: zalgo) { all = $0 }
when2(on: zalgo, Promise(value: 5), Promise(value: "six")).then(on: zalgo) { pair = "\($0.0) \($0.1)" }
expect(all == [21, 4] && pair == "5 six", "when")

var timedOut = false
Promise<Int>(resolver: { _, _ in }).timeout(after: .now() + 0.05, message: "slow").error { error in
	if case PromiseError.timedOut(let message) = error {
		timedOut = message == "slow"
	}
}
wait("timeout") { timedOut }

// then() and fulfilment from many threads: every callback runs once.
let lock = NSLock()
var calls = 0
var settle: ((Int) -> ())?
let raced = Promise<Int>(resolver: { done, _ in settle = done })
DispatchQueue.concurrentPerform(iterations: 500) { index in
	if index == 250 {
		settle!(1)
	}
	raced.then(on: zalgo) { value in
		lock.lock()
		calls += value
		lock.unlock()
	}
}
expect(calls == 500, "raced callbacks")

var resolved = 0
Task {
	resolved = try await Promise(value: 8).resolveAsync()
}
wait("resolveAsync") { resolved == 8 }

let deduper = PromiseDeduper<String, Int>(options: [])
var made = 0
var finish: ((Int) -> ())?
let make = { () -> Promise<Int> in
	made += 1
	return Promise(resolver: { done, _ in finish = done })
}
let one = deduper.promise(key: "a", createBlock: make)
expect(deduper.promise(key: "a", createBlock: make) === one && made == 1, "one promise while pending")
finish!(1)
_ = deduper.promise(key: "a", createBlock: make)
expect(made == 2, "a new one afterwards")

let deferred = OnlyOnceDeferredPromise<Int>()
var got: [Int] = []
deferred.promise!.then(on: zalgo) { got.append($0) }
deferred.resolve(1)
deferred.resolve(2)
expect(got == [1], "only once")

let observable = AsyncObservable(value: 1)
var values: [Int] = []
let token = observable.onNext(on: zalgo, eager: true) { values.append($0) }
observable.next(value: 2, quiet: false)
observable.next(value: 3, quiet: true)
token.dispose()
observable.next(value: 4, quiet: false)
expect(values == [1, 2], "observable")
do {
	final class Owner {}
	let owner = Owner()
	observable.onNext(on: zalgo, eager: false) { values.append($0) }.dispose(on: owner)
	observable.next(value: 5, quiet: false)
}
observable.next(value: 6, quiet: false)
expect(values == [1, 2, 5], "dispose(on:)")

var main = false, synced = false
syncOnMain { main = true }
asyncMain { synced = DispatchQueue.main.syncValue { true } ?? false }
wait("main queue helpers") { main && synced }
var group = false
DispatchGroup().notifySyncIfEmpty(queue: .main) { group = true }
expect(group, "empty group")

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
