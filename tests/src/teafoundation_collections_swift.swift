// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the collections, locks and Foundation additions of TeaFoundation. The framework has no public
// documentation, so this checks what Darling decided.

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

expect(NonEmpty([Int]()) == nil, "empty")
var some = NonEmpty([3, 1, 2])!
expect(some.count == 3 && some.first == 3 && some.last == 2 && some.max() == 3, "non-empty")
expect(some.map { $0 * 2 }.elements == [6, 2, 4] && some == NonEmpty(arrayWith: 3, 1, 2), "map and ==")
some.rawElements.append(9)
expect(Array(some) == [3, 1, 2, 9] && some[1] == 1, "collection")
expect([1, 2].safe[1] == 2 && [1, 2].safe[2] == nil && [1, 2].safe[-1] == nil, "safe")

let lock = UnfairLock(options: [.dataSynchronization])
var counter = 0
DispatchQueue.concurrentPerform(iterations: 1000) { _ in lock.sync { counter += 1 } }
expect(counter == 1000, "UnfairLock")
expect(lock.sync { 5 } == 5, "sync result")

let atomic = Atomic(wrappedValue: 1)
atomic.wrappedValue = 2
expect(atomic.wrappedValue == 2, "Atomic")

var loads = 0
let lazy = Lazy<Int>(options: []) {
	usleep(1000)
	loads += 1
	return 4
}
DispatchQueue.concurrentPerform(iterations: 64) { _ in _ = lazy.value }
expect(loads == 1 && lazy.value == 4 && lazy == Lazy(options: []) { 4 }, "Lazy loads once")

let cache = Cache<String, Int>(["a": 1])
cache["b"] = 2
cache["a"] = nil
expect(cache["a"] == nil && cache["b"] == 2, "Cache")

let recent = LRUCache<String, Int>(maxSize: 2)
recent.cache(value: 0, for: "keep", expires: false)
recent.cache(value: 1, for: "a", expires: true)
recent.cache(value: 2, for: "b", expires: true)
_ = recent["a"]
recent.cache(value: 3, for: "c", expires: true)
expect(recent["a"] == 1 && recent["b"] == nil && recent["c"] == 3 && recent["keep"] == 0, "LRUCache")

let machine = StateMachine<Int, String>(state: 0)
machine.add(transition: StateMachineTransition(state: 1).didEnter { _ in })
expect((try? machine.fire(event: "go")) == nil, "no transition is known")

var calendar = Calendar(identifier: .gregorian)
calendar.timeZone = TimeZone(identifier: "UTC")!
let epoch = Date(timeIntervalSince1970: 0)
let later = epoch.addDays(1, calendar: calendar).addMinutes(1, calendar: calendar).addSeconds(1, calendar: calendar)
expect(later.timeIntervalSince1970 == 86461, "Date")
expect(!Locale(identifier: "en_US").textDirectionIsRTL && Locale(identifier: "he_IL").textDirectionIsRTL, "direction")
expect(URL(string: "s://h?a=1&b=2")!.queryItem(for: "b") == "2", "queryItem")
expect("straße".uppercasedWithPreferredLocale() == "STRASSE", "uppercase")
expect([1, 2, 1, 3].unique { $0 } == [1, 2, 3], "unique")
expect(["bb", "a", "cc"].sorting { $0.count } == ["a", "bb", "cc"], "sorting")
expect([1, 2, 3].total == 6, "total")
expect([1, 3, 3, 5].insertionIndex(of: 3, orderBy: <) == 3, "insertionIndex")
expect([1, 2, 3].chunk(by: 2) == [[1, 2], [3]] && [1].chunk(by: 0).isEmpty, "chunk")
expect(["a": 1].mapKeysAndValues { ($1, $0) } == [1: "a"], "mapKeysAndValues")
let format = NSAttributedString(string: "%@ and %@")
let filled = NSAttributedString(format, arguments: NSAttributedString(string: "%@"), NSAttributedString(string: "b"))
expect(filled.string == "%@ and b", "attributed format")
let key = NSAttributedString.Key("k")
expect(filled.addingAttribute(key, value: 1).attribute(key, at: filled.length - 1, effectiveRange: nil) != nil, "attribute")

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
