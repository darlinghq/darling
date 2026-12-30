// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import FeatureFlags
import FindMyBase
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

private enum TestError: Error, Equatable {
	case callerFailed
}

private struct CustomFeatureKey: FeatureFlagsKey {
	let domain: StaticString
	let feature: StaticString
}

private func checkSymbols() {
	let path = "/System/Library/PrivateFrameworks/FindMyBase.framework/Versions/A/FindMyBase"
	guard let handle = dlopen(path, RTLD_NOW) else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen FindMyBase failed: \(err)")
		return
	}
	defer { dlclose(handle) }

	let requiredSymbols = [
		"$s10FindMyBase10SystemInfoO10isKoreaSKUSbvgZ",
		"$s10FindMyBase10SystemInfoO15isInternalBuildSbvgZ",
		"$s10FindMyBase11withTimeout_5blockxs8DurationV_xyYaYbKctYaKs8SendableRzlF",
		"$s10FindMyBase11withTimeout_5blockxs8DurationV_xyYaYbKctYaKs8SendableRzlFTu",
		"$s10FindMyBase16isFeatureEnabledySb0E5Flags0eG3Key_pF",
		"$s10FindMyBase7FeatureO0aB0O0D5Flags0dE3KeyAAMc",
		"$s10FindMyBase7FeatureO0aB0O11spPlaySoundyA2EmFWC",
		"$s10FindMyBase7FeatureO0aB0O13flyingUnicornyA2EmFWC",
		"$s10FindMyBase7FeatureO0aB0O14spPlaySoundAllyA2EmFWC",
		"$s10FindMyBase7FeatureO0aB0O16separationAlertsyA2EmFWC",
		"$s10FindMyBase7FeatureO0aB0O22springfieldIntegrationyA2EmFWC",
		"$s10FindMyBase7FeatureO0aB0O9baAirpodsyA2EmFWC",
		"$s10FindMyBase7FeatureO0aB0OMa",
		"$s2os21OSAllocatedUnfairLockV10FindMyBaseE14callAsFunctionyqd__qd__yYbKXEKs8SendableRd__lF",
		"$sSa10FindMyBaseSHRzlE7uniquedSayxGyF",
	]

	for sym in requiredSymbols {
		check(dlsym(handle, sym) != nil, "missing symbol \(sym)")
	}
}

private func checkSyncAPIs() {
	check(!SystemInfo.isKoreaSKU, "SystemInfo.isKoreaSKU is false")
	check(!SystemInfo.isInternalBuild, "SystemInfo.isInternalBuild is false")

	let features: [Feature.FindMy] = [
		.spPlaySound,
		.flyingUnicorn,
		.spPlaySoundAll,
		.separationAlerts,
		.springfieldIntegration,
		.baAirpods,
	]
	let featureNames = Set(features.map { String(describing: $0.feature) })
	check(featureNames.count == 6, "Feature.FindMy feature names distinct")
	for key in features {
		check(!String(describing: key.domain).isEmpty, "Feature.FindMy.domain non-empty")
		check(
			FindMyBase.isFeatureEnabled(key) == FeatureFlags.isFeatureEnabled(key),
			"FindMyBase.isFeatureEnabled matches FeatureFlags.isFeatureEnabled for \(key.feature)"
		)
	}
	let enabledKey = CustomFeatureKey(domain: "Foundation", feature: "NSSwiftURL")
	let disabledKey = CustomFeatureKey(domain: "FindMyBaseTest", feature: "UnknownFlag")
	check(FindMyBase.isFeatureEnabled(enabledKey), "FindMyBase.isFeatureEnabled returns true for enabled flag")
	check(!FindMyBase.isFeatureEnabled(disabledKey), "FindMyBase.isFeatureEnabled returns false for unknown flag")

	check(([Int]()).uniqued() == [], "empty Array.uniqued()")
	check([7].uniqued() == [7], "single-element Array.uniqued()")
	check([3, 1, 2, 1, 3, 4, 2].uniqued() == [3, 1, 2, 4], "Int Array.uniqued() preserves first-occurrence order")
	check(["b", "a", "b", "c", "a"].uniqued() == ["b", "a", "c"], "String Array.uniqued() preserves order")

	let voidLock = OSAllocatedUnfairLock()
	let value = voidLock { 42 }
	check(value == 42, "OSAllocatedUnfairLock.callAsFunction returns value")

	do {
		let _: Int = try voidLock {
			throw TestError.callerFailed
		}
		check(false, "OSAllocatedUnfairLock.callAsFunction should rethrow")
	} catch let err as TestError {
		check(err == .callerFailed, "OSAllocatedUnfairLock.callAsFunction rethrows caller error")
	} catch {
		check(false, "OSAllocatedUnfairLock.callAsFunction threw unexpected error: \(error)")
	}
	check(voidLock { 99 } == 99, "OSAllocatedUnfairLock unlocked after throwing callAsFunction")

	let stateLock = OSAllocatedUnfairLock(initialState: 123)
	check(stateLock { "ok" } == "ok", "stateful OSAllocatedUnfairLock.callAsFunction works")
}

private func checkAsyncAPIs() async {
	// Concurrent OSAllocatedUnfairLock.callAsFunction contention test.
	let sharedLock = OSAllocatedUnfairLock()
	final class Box: @unchecked Sendable {
		var n = 0
	}
	let box = Box()
	await withTaskGroup(of: Void.self) { group in
		for _ in 0..<8 {
			group.addTask {
				for _ in 0..<250 {
					sharedLock {
						box.n += 1
					}
				}
			}
		}
	}
	check(sharedLock { box.n } == 2000, "OSAllocatedUnfairLock.callAsFunction serializes concurrent mutations")

	// Fast block returns result before timeout.
	do {
		let fast = try await withTimeout(.seconds(5)) {
			await Task.yield()
			return "fast-ok"
		}
		check(fast == "fast-ok", "withTimeout returns block value when completed in time")
	} catch {
		check(false, "withTimeout fast path threw unexpectedly: \(error)")
	}

	// Throwing block propagates caller error immediately without waiting for timeout.
	do {
		let _: Int = try await withTimeout(.seconds(30)) {
			throw TestError.callerFailed
		}
		check(false, "withTimeout should propagate caller error")
	} catch let err as TestError {
		check(err == .callerFailed, "withTimeout propagates caller error")
	} catch {
		check(false, "withTimeout threw unexpected error: \(error)")
	}

	// Slow block exceeding timeout throws FindMyBaseTimeoutError.timedOut and cancels the block.
	let cancelled = OSAllocatedUnfairLock(initialState: false)
	do {
		let _: Int = try await withTimeout(.milliseconds(50)) {
			do {
				try await Task.sleep(for: .seconds(10))
			} catch is CancellationError {
				cancelled.withLock { $0 = true }
				throw CancellationError()
			}
			return 1
		}
		check(false, "withTimeout should have timed out on slow block")
	} catch FindMyBaseTimeoutError.timedOut {
		check(cancelled.withLock { $0 }, "withTimeout cancels slow block on timeout")
	} catch {
		check(false, "withTimeout slow block threw unexpected error: \(error)")
	}

	// Zero and negative durations time out immediately.
	for nonPositive in [Duration.zero, Duration.milliseconds(-10)] {
		do {
			let _: Int = try await withTimeout(nonPositive) { 1 }
			check(false, "withTimeout(\(nonPositive)) should time out")
		} catch FindMyBaseTimeoutError.timedOut {
			// expected
		} catch {
			check(false, "withTimeout(\(nonPositive)) threw unexpected error: \(error)")
		}
	}

	// Already-cancelled parent task throws CancellationError without running block.
	let ranWhenCancelled = OSAllocatedUnfairLock(initialState: false)
	let cancelGate1 = OSAllocatedUnfairLock(initialState: false)
	let cancelledTask = Task {
		while !cancelGate1.withLock({ $0 }) {
			await Task.yield()
		}
		_ = try await withTimeout(.seconds(5)) {
			ranWhenCancelled.withLock { $0 = true }
			return 1
		}
	}
	cancelledTask.cancel()
	cancelGate1.withLock { $0 = true }
	do {
		_ = try await cancelledTask.value
		check(false, "already-cancelled withTimeout should throw CancellationError")
	} catch is CancellationError {
		check(!ranWhenCancelled.withLock { $0 }, "already-cancelled withTimeout did not run block")
	} catch {
		check(false, "already-cancelled withTimeout threw unexpected error: \(error)")
	}

	// Already-cancelled parent task with zero duration still throws CancellationError.
	let cancelGate2 = OSAllocatedUnfairLock(initialState: false)
	let cancelledZeroTask = Task {
		while !cancelGate2.withLock({ $0 }) {
			await Task.yield()
		}
		_ = try await withTimeout(.zero) { 1 }
	}
	cancelledZeroTask.cancel()
	cancelGate2.withLock { $0 = true }
	do {
		_ = try await cancelledZeroTask.value
		check(false, "already-cancelled withTimeout(.zero) should throw CancellationError")
	} catch is CancellationError {
		// expected
	} catch {
		check(false, "already-cancelled withTimeout(.zero) threw unexpected error: \(error)")
	}

	// Mid-flight parent cancellation cancels block and throws CancellationError.
	let started = OSAllocatedUnfairLock(initialState: false)
	let midFlight = Task {
		try await withTimeout(.seconds(10)) {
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
		check(false, "mid-flight cancelled withTimeout should throw CancellationError")
	} catch is CancellationError {
		// expected
	} catch {
		check(false, "mid-flight cancelled withTimeout threw unexpected error: \(error)")
	}
}

checkSymbols()
checkSyncAPIs()
await checkAsyncAPIs()

let totalFailures = failureLock.withLock { $0 }
if totalFailures != 0 {
	fputs("FAIL findmybase_swift: \(totalFailures) failure(s)\n", stderr)
	exit(1)
}
print("PASS findmybase_swift")
