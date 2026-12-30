// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import Foundation
import MapsUI
import MapsUIShim

private final class FailureCounter: @unchecked Sendable {
	private let lock = NSLock()
	private var count = 0

	func recordFailure(_ msg: String) {
		lock.lock()
		fputs("FAIL: \(msg)\n", stderr)
		count += 1
		lock.unlock()
	}

	func total() -> Int {
		lock.lock()
		defer { lock.unlock() }
		return count
	}
}

private let failureCounter = FailureCounter()

private func check(_ cond: Bool, _ msg: String) {
	if !cond {
		failureCounter.recordFailure(msg)
	}
}

private final class DummyLayoutItem: NSObject, MULayoutItem {}
private final class DummyMapItem: NSObject, GEOMapItem {}
private enum SampleError: Error, Equatable {
	case boom
}

private final class AtomicInt: @unchecked Sendable {
	private let lock = NSLock()
	private var value = 0

	func increment() -> Int {
		lock.lock()
		defer { lock.unlock() }
		value += 1
		return value
	}

	func load() -> Int {
		lock.lock()
		defer { lock.unlock() }
		return value
	}
}

private final class DoneSignal: @unchecked Sendable {
	private let condition = NSCondition()
	private var done = false

	func signal() {
		condition.lock()
		done = true
		condition.broadcast()
		condition.unlock()
	}

	func wait(timeoutSeconds: TimeInterval) -> Bool {
		let deadline = Date(timeIntervalSinceNow: timeoutSeconds)
		condition.lock()
		defer { condition.unlock() }
		while !done {
			if !condition.wait(until: deadline) {
				return done
			}
		}
		return true
	}
}

private func checkSymbols() {
	let path = "/System/iOSSupport/System/Library/PrivateFrameworks/MapsUI.framework/Versions/A/MapsUI"
	guard let handle = dlopen(path, RTLD_NOW) else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen MapsUI failed: \(err)")
		return
	}
	defer { dlclose(handle) }

	let requiredSymbols = [
		"$s6MapsUI10EdgeLayoutC4item9containerACSo12MULayoutItem_p_SoAF_ptcfC",
		"$s6MapsUI10EdgeLayoutC5edgesSo017NSDirectionalRectC0VvsTj",
		"$s6MapsUI10EdgeLayoutC6insetsSo013NSDirectionalC6InsetsVvsTj",
		"$s6MapsUI10EdgeLayoutCMa",
		"$s6MapsUI13ItemPreloaderC5fetchxyYaKFTjTu",
		"$s6MapsUI13ItemPreloaderC7preloadyyYaFTjTu",
		"$s6MapsUI13ItemPreloaderC8providerACyxGxyYaKc_tcfC",
		"$s6MapsUI13ItemPreloaderCMn",
		"$s6MapsUI16ConstraintLayoutC8activateyyF",
		"$s6MapsUI16RNGEOConversionsC22captureConversionEvent_03subF07mapItem8snapShotySo11GEOUIActionV_So11GEOUITargetVSo06GEOMapI0_pSgSo24GEOAPUserSessionSnapshotCSgtFZTj",
		"$s6MapsUI16RNGEOConversionsCMa",
		"$sSS6MapsUIE18_mapsui_nilIfEmptySSSgvg",
		"$sSS6MapsUIE23_mapsui_quotedForLocaleSSvg",
	]

	for sym in requiredSymbols {
		check(dlsym(handle, sym) != nil, "missing symbol \(sym)")
	}
}

private func checkSyncAPIs() {
	let item = DummyLayoutItem()
	let container = DummyLayoutItem()
	let layout = EdgeLayout(item: item, container: container)
	check(layout.item === item, "EdgeLayout.item")
	check(layout.container === container, "EdgeLayout.container")
	check(layout.edges == .all, "EdgeLayout default edges")
	check(!layout.isActive, "EdgeLayout starts inactive")

	layout.edges = [.top, .leading]
	check(layout.edges == [.top, .leading], "EdgeLayout.edges setter")

	layout.insets = NSDirectionalEdgeInsets(top: 4, leading: 8, bottom: 12, trailing: 16)
	check(
		layout.insets.top == 4 && layout.insets.leading == 8
			&& layout.insets.bottom == 12 && layout.insets.trailing == 16,
		"EdgeLayout.insets setter"
	)

	layout.activate()
	check(layout.isActive, "ConstraintLayout.activate marks layout active")

	let base = ConstraintLayout()
	check(!base.isActive, "ConstraintLayout starts inactive")
	base.activate()
	check(base.isActive, "ConstraintLayout.activate")

	let mapItem = DummyMapItem()
	RNGEOConversions.captureConversionEvent(GEOUIAction(rawValue: 0), subEvent: GEOUITarget(rawValue: 0), mapItem: nil, snapShot: nil)
	RNGEOConversions.captureConversionEvent(GEOUIAction(rawValue: 1), subEvent: GEOUITarget(rawValue: 2), mapItem: mapItem, snapShot: nil)

	check(""._mapsui_nilIfEmpty == nil, "empty String._mapsui_nilIfEmpty is nil")
	check(" "._mapsui_nilIfEmpty == " ", "whitespace String._mapsui_nilIfEmpty preserved")
	check("park"._mapsui_nilIfEmpty == "park", "non-empty String._mapsui_nilIfEmpty")

	let expectedBegin = Locale.current.quotationBeginDelimiter ?? "\""
	let expectedEnd = Locale.current.quotationEndDelimiter ?? "\""
	let quoted = "Central Park"._mapsui_quotedForLocale
	check(quoted == "\(expectedBegin)Central Park\(expectedEnd)", "String._mapsui_quotedForLocale wraps with locale quotes")
	check(quoted.count > "Central Park".count, "String._mapsui_quotedForLocale adds delimiters")
	check(""._mapsui_quotedForLocale == "\(expectedBegin)\(expectedEnd)", "empty String._mapsui_quotedForLocale wraps with locale quotes")
}

private func checkItemPreloaderAsync() {
	let signal = DoneSignal()
	Task {
		// 1. preload() followed by multiple fetch() calls runs provider once.
		let calls1 = AtomicInt()
		let preloader1 = ItemPreloader<String> {
			_ = calls1.increment()
			return "loaded-once"
		}
		await preloader1.preload()
		await preloader1.preload()
		do {
			let v1 = try await preloader1.fetch()
			let v2 = try await preloader1.fetch()
			check(v1 == "loaded-once" && v2 == "loaded-once", "ItemPreloader returns preloaded value")
			check(calls1.load() == 1, "ItemPreloader invokes provider exactly once across preload + fetches")
		} catch {
			check(false, "ItemPreloader unexpected throw: \(error)")
		}

		// 2. Concurrent preload() and fetch() calls across suspension share one provider load.
		let calls2 = AtomicInt()
		let preloader2 = ItemPreloader<Int> {
			let n = calls2.increment()
			await Task.yield()
			return n * 10
		}
		do {
			let values = try await withThrowingTaskGroup(of: Int.self) { group in
				for i in 0..<8 {
					group.addTask {
						if i % 2 == 0 {
							await preloader2.preload()
						}
						return try await preloader2.fetch()
					}
				}
				var results: [Int] = []
				for try await v in group {
					results.append(v)
				}
				return results
			}
			check(values.count == 8 && values.allSatisfy { $0 == 10 }, "concurrent ItemPreloader callers share cached value")
			check(calls2.load() == 1, "concurrent ItemPreloader callers invoke provider exactly once")
		} catch {
			check(false, "concurrent ItemPreloader threw: \(error)")
		}

		// 3. Throwing provider does not crash preload(), and fetch() propagates the error.
		let calls3 = AtomicInt()
		let failingPreloader = ItemPreloader<Int> {
			_ = calls3.increment()
			throw SampleError.boom
		}
		await failingPreloader.preload()
		do {
			_ = try await failingPreloader.fetch()
			check(false, "failing ItemPreloader should have thrown")
		} catch let err as SampleError {
			check(err == .boom && calls3.load() == 1, "failing ItemPreloader propagates SampleError.boom")
		} catch {
			check(false, "failing ItemPreloader threw unexpected error: \(error)")
		}

		signal.signal()
	}

	check(signal.wait(timeoutSeconds: 15), "ItemPreloader async test completed before timeout")
}

checkSymbols()
checkSyncAPIs()
checkItemPreloaderAsync()

let totalFailures = failureCounter.total()
if totalFailures != 0 {
	fputs("FAIL mapsui_swift: \(totalFailures) failure(s)\n", stderr)
	exit(1)
}
print("PASS mapsui_swift")
