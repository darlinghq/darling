// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// ReadingHistoryDataStore implementation and streak computation for BookDataStore.
// GUESS throughout where inferred from dynamic import tables.

import BookDataStoreShim
@preconcurrency import Foundation

private struct WeakHistoryObserver {
	weak var owner: AnyObject?
	let callback: () -> Void
}

public final class ReadingHistoryDataStore: ReadingHistoryDataSource {
	public struct Config: Equatable, Hashable, Sendable {
		public let dataPruningEnabled: Bool
		public let historicalMonthsToKeep: Int

		public init(dataPruningEnabled: Bool, historicalMonthsToKeep: Int) {
			self.dataPruningEnabled = dataPruningEnabled
			self.historicalMonthsToKeep = historicalMonthsToKeep
		}
	}

	private static let cachedKey = "BDSReadingHistoryCache"

	private let lock = NSLock()
	private let mutationLock = NSRecursiveLock()
	private let goals: ReadingGoalsStateProvider
	private let modelProvider: ReadingHistoryModelProvider
	private let transactionProvider: BDSOSTransactionProviding
	private let config: Config
	private let userDefaults: Foundation.UserDefaults
	private let currentDate: () -> Date
	private var observers: [WeakHistoryObserver] = []
	private var notificationTokens: [NSObjectProtocol] = []
	private weak var _updateCollector: ReadingHistoryUpdateCollecting?

	public var updateCollector: ReadingHistoryUpdateCollecting? {
		get {
			lock.lock()
			defer { lock.unlock() }
			return _updateCollector
		}
		set {
			lock.lock()
			_updateCollector = newValue
			lock.unlock()
		}
	}

	public static func clearCachedData(in userDefaults: Foundation.UserDefaults) {
		userDefaults.removeObject(forKey: cachedKey)
	}

	public init(
		goals: ReadingGoalsStateProvider,
		modelProvider: ReadingHistoryModelProvider,
		transactionProvider: BDSOSTransactionProviding,
		config: Config,
		userDefaults: Foundation.UserDefaults,
		currentDate: @escaping () -> Date
	) {
		self.goals = goals
		self.modelProvider = modelProvider
		self.transactionProvider = transactionProvider
		self.config = config
		self.userDefaults = userDefaults
		self.currentDate = currentDate
	}

	deinit {
		let center = NotificationCenter.default
		for token in notificationTokens {
			center.removeObserver(token)
		}
	}

	public func observeSignificantDateChange(_ notificationName: Notification.Name) {
		let token = NotificationCenter.default.addObserver(
			forName: notificationName,
			object: nil,
			queue: nil
		) { [weak self] _ in
			self?.notifyObservers()
		}
		lock.lock()
		notificationTokens.append(token)
		lock.unlock()
	}

	public func addObserver(_ observer: AnyObject, modelChange: @escaping () -> Void) {
		lock.lock()
		observers.removeAll { $0.owner == nil }
		observers.append(WeakHistoryObserver(owner: observer, callback: modelChange))
		lock.unlock()
	}

	public func increment(date: Date, by seconds: Int) {
		guard seconds > 0, date.timeIntervalSinceReferenceDate.isFinite else { return }
		let key = ReadingHistoryModel.DayKey(date)
		let goalSeconds = safeGoalSeconds()
		let tx = transactionProvider.createTransaction?(withName: "BDSReadingHistoryIncrement")
		mutationLock.lock()
		var updatedModel = modelProvider.model
		let existing = updatedModel.days[key] ?? ReadingHistoryDay(readingTime: 0, goal: goalSeconds)
		let (sum, overflow) = existing.readingTime.addingReportingOverflow(seconds)
		let updatedDay = ReadingHistoryDay(
			readingTime: overflow ? Int.max : sum,
			goal: existing.goal > 0 ? existing.goal : goalSeconds
		)
		updatedModel.days[key] = updatedDay
		if let existingEp = updatedModel.dayEpochs[key], existingEp <= updatedModel.clearEpoch {
			updatedModel.dayEpochs.removeValue(forKey: key)
		}
		pruneIfNeeded(&updatedModel)
		try? modelProvider.sync(updatedModel)
		mutationLock.unlock()
		withExtendedLifetime(tx) {}
		updateCollector?.readingTimeDidIncrement(date: date, day: updatedDay)
		notifyObservers()
	}

	public func clearToday() {
		let now = currentDate()
		guard now.timeIntervalSinceReferenceDate.isFinite else { return }
		let key = ReadingHistoryModel.DayKey(now)
		let tx = transactionProvider.createTransaction?(withName: "BDSReadingHistoryClearToday")
		mutationLock.lock()
		var updatedModel = modelProvider.model
		let nextEpoch = max(updatedModel.dayEpochs[key] ?? 0, updatedModel.clearEpoch) &+ 1
		updatedModel.dayEpochs[key] = nextEpoch
		updatedModel.days.removeValue(forKey: key)
		try? modelProvider.sync(updatedModel)
		mutationLock.unlock()
		withExtendedLifetime(tx) {}
		notifyObservers()
	}

	public func clearData() {
		let tx = transactionProvider.createTransaction?(withName: "BDSReadingHistoryClearData")
		mutationLock.lock()
		ReadingHistoryDataStore.clearCachedData(in: userDefaults)
		var cleared = ReadingHistoryModel()
		let prev = modelProvider.model
		let maxDayEpoch = prev.dayEpochs.values.max() ?? 0
		cleared.clearEpoch = max(prev.clearEpoch, maxDayEpoch) &+ 1
		try? modelProvider.sync(cleared)
		mutationLock.unlock()
		withExtendedLifetime(tx) {}
		notifyObservers()
	}

	public func readingHistoryDay(for date: Date) -> ReadingHistory.Day {
		let key = ReadingHistoryModel.DayKey(date)
		let goalSeconds = safeGoalSeconds()
		if let stored = modelProvider.model.days[key] {
			return ReadingHistory.Day(
				readingTime: stored.readingTime,
				goal: stored.goal,
				isStreakDay: stored.isStreakDay
			)
		}
		return ReadingHistory.Day(readingTime: 0, goal: goalSeconds, isStreakDay: false)
	}

	public func readingHistory(range: (start: Date, end: Date)) -> [ReadingHistory.DayEntry] {
		guard range.start <= range.end else { return [] }
		let startKey = ReadingHistoryModel.DayKey(range.start)
		let endKey = ReadingHistoryModel.DayKey(range.end)
		return modelProvider.model.days
			.filter { $0.key >= startKey && $0.key <= endKey }
			.sorted { $0.key < $1.key }
			.map { key, day in
				ReadingHistory.DayEntry(
					date: key.isoString,
					day: ReadingHistory.Day(
						readingTime: day.readingTime,
						goal: day.goal,
						isStreakDay: day.isStreakDay
					)
				)
			}
	}

	public func readingHistoryState(range: (start: Date, end: Date), currentTime: Date) -> ReadingHistory.State {
		let today = readingHistoryDay(for: currentTime)
		let entries = readingHistory(range: range)
		let streaks = computeStreaks(model: modelProvider.model, currentTime: currentTime)
		return ReadingHistory.State(
			today: today,
			readingHistory: entries,
			currentStreak: streaks.current,
			longestStreak: streaks.longest
		)
	}

	public func readingHistoryModelSnapshot(currentTime: Date) -> ReadingHistory.ModelSnapshot {
		let modelState = modelProvider.observable.value
		let today = readingHistoryDay(for: currentTime)
		let streaks = computeStreaks(model: modelState.model, currentTime: currentTime)
		let values = ReadingHistory.ModelSnapshot.ModelValues(
			readingDay: today,
			longestStreak: streaks.longest
		)
		return ReadingHistory.ModelSnapshot(
			loaded: modelState.loaded,
			lastSource: modelState.source,
			modelValues: values,
			remoteModelValues: modelState.source == .remote ? values : nil
		)
	}

	private func safeGoalSeconds() -> Int {
		let raw = goals.state.streakDayGoal
		guard raw.isFinite, raw > 0 else {
			return Int(ReadingGoals.State.default.streakDayGoal)
		}
		let maxSafe = Double(Int.max / 2)
		let clamped = min(max(raw.rounded(), 1.0), maxSafe)
		return Int(clamped)
	}

	private func pruneIfNeeded(_ model: inout ReadingHistoryModel) {
		guard config.dataPruningEnabled, config.historicalMonthsToKeep > 0 else { return }
		let now = currentDate()
		guard now.timeIntervalSinceReferenceDate.isFinite else { return }
		var cal = Calendar(identifier: .gregorian)
		cal.timeZone = TimeZone(secondsFromGMT: 0) ?? .current
		guard let cutoff = cal.date(byAdding: .month, value: -config.historicalMonthsToKeep, to: now) else {
			return
		}
		let cutoffKey = ReadingHistoryModel.DayKey(cutoff)
		for key in Array(model.days.keys) where key < cutoffKey {
			let nextEpoch = max(model.dayEpochs[key] ?? 0, model.clearEpoch) &+ 1
			model.dayEpochs[key] = nextEpoch
			model.days.removeValue(forKey: key)
		}
	}

	private func computeStreaks(model: ReadingHistoryModel, currentTime: Date) -> (current: Int, longest: ReadingHistory.Streak?) {
		let todayKey = ReadingHistoryModel.DayKey(currentTime)
		let streakKeys = model.days
			.filter { $0.value.isStreakDay && $0.key <= todayKey }
			.map(\.key)
			.sorted()
		guard !streakKeys.isEmpty else {
			return (0, nil)
		}
		var bestLen = 1
		var bestEnd = streakKeys[0]
		var runLen = 1
		for idx in 1..<streakKeys.count {
			if streakKeys[idx - 1].isTheDayBefore(streakKeys[idx]) {
				runLen += 1
			} else {
				runLen = 1
			}
			if runLen >= bestLen {
				bestLen = runLen
				bestEnd = streakKeys[idx]
			}
		}
		var currentLen = 0
		if let last = streakKeys.last, last == todayKey || last.isTheDayBefore(todayKey) {
			currentLen = 1
			var idx = streakKeys.count - 1
			while idx > 0 && streakKeys[idx - 1].isTheDayBefore(streakKeys[idx]) {
				currentLen += 1
				idx -= 1
			}
		}
		let longest = bestEnd.toDate().map { ReadingHistory.Streak(length: bestLen, endDate: $0) }
		return (currentLen, longest)
	}

	private func notifyObservers() {
		lock.lock()
		observers.removeAll { $0.owner == nil }
		let callbacks = observers.map(\.callback)
		lock.unlock()
		for callback in callbacks {
			callback()
		}
	}
}
