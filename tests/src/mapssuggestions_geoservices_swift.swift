// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import Foundation
import GeoServices
import GeoServicesShim
import MapsSuggestions
import os

private let failureLock = OSAllocatedUnfairLock(initialState: 0)

private func check(_ cond: Bool, _ msg: String) {
	if !cond {
		failureLock.withLock { count in
			fputs("FAIL: \(msg)\n", stderr)
			count += 1
		}
	}
}

private final class DummyMapItem: NSObject, GEOMapItem {}

private enum SampleError: Error, Equatable {
	case callerFailed
}

private final class WrapperHolder: @unchecked Sendable {
	@MapsSuggestionsThreadSafe var label: String = "initial"
	@MapsSuggestionsThreadSafe var counter: Int = 0
}

private func checkSymbols() {
	let msPath = "/System/Library/PrivateFrameworks/MapsSuggestions.framework/Versions/A/MapsSuggestions"
	if let msHandle = dlopen(msPath, RTLD_NOW) {
		defer { dlclose(msHandle) }
		let msSymbols = [
			"$s15MapsSuggestions0aB10ThreadSafeV12wrappedValueACyxGx_tcfC",
			"$s15MapsSuggestions0aB10ThreadSafeV12wrappedValuexvg",
			"$s15MapsSuggestions0aB10ThreadSafeV12wrappedValuexvs",
			"$s15MapsSuggestions0aB10ThreadSafeVMa",
			"$s15MapsSuggestions0aB10ThreadSafeVMn",
		]
		for sym in msSymbols {
			check(dlsym(msHandle, sym) != nil, "missing MapsSuggestions symbol \(sym)")
		}
	} else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen MapsSuggestions failed: \(err)")
	}

	let geoPath = "/System/Library/PrivateFrameworks/GeoServices.framework/Versions/A/GeoServices"
	if let geoHandle = dlopen(geoPath, RTLD_NOW) {
		defer { dlclose(geoHandle) }
		let geoSymbols = [
			"$s11GeoServices14runWithTimeout7seconds5blockxSd_xyYaYbKctYaKs8SendableRzlF",
			"$s11GeoServices14runWithTimeout7seconds5blockxSd_xyYaYbKctYaKs8SendableRzlFTu",
			"$s11GeoServices25GEOCategoryTaxonomyMapperC15categoryStrings3for7mapItemSaySSGAA0cD0O_So06GEOMapJ0_ptYaF",
			"$s11GeoServices25GEOCategoryTaxonomyMapperC15categoryStrings3for7mapItemSaySSGAA0cD0O_So06GEOMapJ0_ptYaFTu",
			"$s11GeoServices25GEOCategoryTaxonomyMapperCMa",
		]
		for sym in geoSymbols {
			check(dlsym(geoHandle, sym) != nil, "missing GeoServices symbol \(sym)")
		}
	} else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen GeoServices failed: \(err)")
	}
}

private func checkMapsSuggestionsSync() {
	let holder = WrapperHolder()
	check(holder.label == "initial", "MapsSuggestionsThreadSafe initial string")
	holder.label = "updated"
	check(holder.label == "updated", "MapsSuggestionsThreadSafe updated string")
	check(holder.counter == 0, "MapsSuggestionsThreadSafe initial int")
	holder.counter = 7
	check(holder.counter == 7, "MapsSuggestionsThreadSafe updated int")

	let box = MapsSuggestionsThreadSafe(wrappedValue: 10)
	let copy = box
	copy.wrappedValue = 42
	check(box.wrappedValue == 42, "MapsSuggestionsThreadSafe copies share locked storage")

	// Replacing a stored object whose deinit reads wrappedValue must not deadlock.
	final class ReentrantDeinitBox: @unchecked Sendable {
		var observedOnDeinit: Bool = false
		let readWrapper: () -> Bool

		init(readWrapper: @escaping () -> Bool) {
			self.readWrapper = readWrapper
		}

		deinit {
			observedOnDeinit = readWrapper()
		}
	}

	let reentrantRead = OSAllocatedUnfairLock(initialState: false)
	let objWrapper = MapsSuggestionsThreadSafe<ReentrantDeinitBox?>(wrappedValue: nil)
	objWrapper.wrappedValue = ReentrantDeinitBox {
		let isNilNow = (objWrapper.wrappedValue == nil)
		reentrantRead.withLock { $0 = isNilNow }
		return isNilNow
	}
	objWrapper.wrappedValue = nil
	check(reentrantRead.withLock { $0 }, "MapsSuggestionsThreadSafe releases displaced value outside lock")
}

private func checkAsyncAPIs() async {
	// Concurrent MapsSuggestionsThreadSafe reads and writes across 8 tasks.
	let shared = MapsSuggestionsThreadSafe(wrappedValue: "seed")
	await withTaskGroup(of: Void.self) { group in
		for i in 0..<8 {
			group.addTask {
				for j in 0..<200 {
					shared.wrappedValue = "t\(i)-\(j)"
					_ = shared.wrappedValue
				}
			}
		}
	}
	check(shared.wrappedValue.hasPrefix("t"), "MapsSuggestionsThreadSafe survives concurrent writes/reads")

	// GEOCategoryTaxonomyMapper returns empty array cleanly.
	let mapper = GEOCategoryTaxonomyMapper()
	let categories = await mapper.categoryStrings(for: .standard, mapItem: DummyMapItem())
	check(categories.isEmpty, "GEOCategoryTaxonomyMapper.categoryStrings returns empty array")

	// runWithTimeout fast path.
	do {
		let value = try await runWithTimeout(seconds: 5.0) {
			await Task.yield()
			return "geo-ok"
		}
		check(value == "geo-ok", "runWithTimeout returns block value")
	} catch {
		check(false, "runWithTimeout fast path threw unexpectedly: \(error)")
	}

	// runWithTimeout infinite/huge timeout runs block without trapping.
	do {
		let infVal = try await runWithTimeout(seconds: .infinity) { 77 }
		let hugeVal = try await runWithTimeout(seconds: 1e20) { 88 }
		check(infVal == 77 && hugeVal == 88, "runWithTimeout handles .infinity and huge finite seconds")
	} catch {
		check(false, "runWithTimeout infinite/huge threw unexpectedly: \(error)")
	}

	// runWithTimeout propagates caller error immediately.
	do {
		let _: Int = try await runWithTimeout(seconds: 30.0) {
			throw SampleError.callerFailed
		}
		check(false, "runWithTimeout should propagate caller error")
	} catch let err as SampleError {
		check(err == .callerFailed, "runWithTimeout propagates SampleError.callerFailed")
	} catch {
		check(false, "runWithTimeout threw unexpected error: \(error)")
	}

	// runWithTimeout slow block times out and cancels child task.
	let cancelled = OSAllocatedUnfairLock(initialState: false)
	do {
		let _: Int = try await runWithTimeout(seconds: 0.05) {
			do {
				try await Task.sleep(for: .seconds(10))
			} catch is CancellationError {
				cancelled.withLock { $0 = true }
				throw CancellationError()
			}
			return 1
		}
		check(false, "runWithTimeout should have timed out on slow block")
	} catch GEOTimeoutError.timedOut {
		check(cancelled.withLock { $0 }, "runWithTimeout cancels slow block on timeout")
	} catch {
		check(false, "runWithTimeout slow block threw unexpected error: \(error)")
	}

	// Non-positive and NaN seconds time out immediately.
	for invalid in [0.0, -1.0, Double.nan, -Double.infinity] {
		do {
			let _: Int = try await runWithTimeout(seconds: invalid) { 1 }
			check(false, "runWithTimeout(\(invalid)) should time out")
		} catch GEOTimeoutError.timedOut {
			// expected
		} catch {
			check(false, "runWithTimeout(\(invalid)) threw unexpected error: \(error)")
		}
	}

	// Already-cancelled parent task throws CancellationError without running block.
	let ranWhenCancelled = OSAllocatedUnfairLock(initialState: false)
	let gate1 = OSAllocatedUnfairLock(initialState: false)
	let cancelledTask = Task {
		while !gate1.withLock({ $0 }) {
			await Task.yield()
		}
		_ = try await runWithTimeout(seconds: 5.0) {
			ranWhenCancelled.withLock { $0 = true }
			return 1
		}
	}
	cancelledTask.cancel()
	gate1.withLock { $0 = true }
	do {
		_ = try await cancelledTask.value
		check(false, "already-cancelled runWithTimeout should throw CancellationError")
	} catch is CancellationError {
		check(!ranWhenCancelled.withLock { $0 }, "already-cancelled runWithTimeout did not run block")
	} catch {
		check(false, "already-cancelled runWithTimeout threw unexpected error: \(error)")
	}

	// Already-cancelled parent task with 0 seconds still throws CancellationError.
	let gate2 = OSAllocatedUnfairLock(initialState: false)
	let cancelledZero = Task {
		while !gate2.withLock({ $0 }) {
			await Task.yield()
		}
		_ = try await runWithTimeout(seconds: 0.0) { 1 }
	}
	cancelledZero.cancel()
	gate2.withLock { $0 = true }
	do {
		_ = try await cancelledZero.value
		check(false, "already-cancelled runWithTimeout(0) should throw CancellationError")
	} catch is CancellationError {
		// expected
	} catch {
		check(false, "already-cancelled runWithTimeout(0) threw unexpected error: \(error)")
	}

	// Mid-flight parent cancellation cancels block and throws CancellationError.
	let started = OSAllocatedUnfairLock(initialState: false)
	let midFlight = Task {
		try await runWithTimeout(seconds: 10.0) {
			started.withLock { $0 = true }
			try await Task.sleep(for: .seconds(10))
			return 1
		}
	}
	while !started.withLock({ $0 }) {
		await Task.yield()
	}
	midFlight.cancel()
	do {
		_ = try await midFlight.value
		check(false, "mid-flight cancelled runWithTimeout should throw CancellationError")
	} catch is CancellationError {
		// expected
	} catch {
		check(false, "mid-flight cancelled runWithTimeout threw unexpected error: \(error)")
	}
}

checkSymbols()
checkMapsSuggestionsSync()
await checkAsyncAPIs()

let totalFailures = failureLock.withLock { $0 }
if totalFailures != 0 {
	fputs("FAIL mapssuggestions_geoservices_swift: \(totalFailures) failure(s)\n", stderr)
	exit(1)
}
print("PASS mapssuggestions_geoservices_swift")
