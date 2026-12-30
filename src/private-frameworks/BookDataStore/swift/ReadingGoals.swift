// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Reading goals state, persistence protocols, data store, and controller for BookDataStore.
// GUESS throughout where inferred from dynamic import tables.

@preconcurrency import Foundation

public enum ReadingGoals {
	// GUESS: daily (seconds) and yearly (books) goal kinds.
	public enum Goal: Int, Equatable, Hashable, Sendable {
		case daily = 0
		case yearly = 1
	}

	public struct State: Equatable, Hashable, Sendable {
		public let streakDayGoal: Double
		public let booksFinishedGoal: Int
		public let isDefaultDailyReadingGoal: Bool
		public let isDefaultYearlyReadingGoal: Bool

		public init(
			streakDayGoal: Double,
			booksFinishedGoal: Int,
			isDefaultDailyReadingGoal: Bool,
			isDefaultYearlyReadingGoal: Bool
		) {
			self.streakDayGoal = streakDayGoal
			self.booksFinishedGoal = booksFinishedGoal
			self.isDefaultDailyReadingGoal = isDefaultDailyReadingGoal
			self.isDefaultYearlyReadingGoal = isDefaultYearlyReadingGoal
		}

		// GUESS: standard default reading goals (5 minutes/day, 3 books/year).
		public static let `default` = State(
			streakDayGoal: 300.0,
			booksFinishedGoal: 3,
			isDefaultDailyReadingGoal: true,
			isDefaultYearlyReadingGoal: true
		)
	}

	public struct StateChange: Equatable, Hashable, Sendable {
		public let state: State

		public init(state: State) {
			self.state = state
		}
	}
}

public protocol ReadingGoalDataStoreProtocol {
	func dictionary(forKey key: String) -> [String: Any]?
	func set(_ value: [String: Any]?, forKey key: String)
}

public protocol ReadingGoalCloudDataStoreProtocol: ReadingGoalDataStoreProtocol {
	static var didChangeExternallyNotification: Notification.Name { get }
	func synchronize() -> Bool
}

public protocol ReadingGoalsStateObserving {
	func addObserver(
		_ observer: AnyObject,
		callback: @escaping (ObservableContainer<ReadingGoals.StateChange>.Event) -> Void
	)
}

public protocol ReadingGoalsStateProvider {
	var state: ReadingGoals.State { get }
	var observable: ReadingGoalsStateObserving { get }
}

public protocol ReadingGoalsEventProcessor {
	func clearData()
	func changeDailyGoal(to value: Double)
	func changeBooksFinishedGoal(to value: Int)
}

public protocol ReadingGoalsDataSource {
	func loadState() -> ReadingGoals.State
	func saveState(_ state: ReadingGoals.State)
	func clearData()
}

private enum ReadingGoalsStorageKeys {
	static let root = "BDSReadingGoalsState"
	static let streakDayGoal = "streakDayGoal"
	static let booksFinishedGoal = "booksFinishedGoal"
	static let isDefaultDaily = "isDefaultDailyReadingGoal"
	static let isDefaultYearly = "isDefaultYearlyReadingGoal"
}

public final class ReadingGoalsDataStore: ReadingGoalsDataSource {
	private let lock = NSLock()
	private let localStore: ReadingGoalDataStoreProtocol
	private let syncStore: ReadingGoalCloudDataStoreProtocol

	public static func clearCachedData(in store: ReadingGoalDataStoreProtocol) {
		store.set(nil, forKey: ReadingGoalsStorageKeys.root)
	}

	public init(localStore: ReadingGoalDataStoreProtocol, syncStore: ReadingGoalCloudDataStoreProtocol) {
		self.localStore = localStore
		self.syncStore = syncStore
	}

	public func loadState() -> ReadingGoals.State {
		lock.lock()
		defer { lock.unlock() }
		let raw = localStore.dictionary(forKey: ReadingGoalsStorageKeys.root)
			?? syncStore.dictionary(forKey: ReadingGoalsStorageKeys.root)
		guard let raw else {
			return .default
		}
		let rawDaily = (raw[ReadingGoalsStorageKeys.streakDayGoal] as? NSNumber)?.doubleValue
		let validDaily = rawDaily.flatMap { ($0.isFinite && $0 > 0) ? $0 : nil }
		let rawYearly = (raw[ReadingGoalsStorageKeys.booksFinishedGoal] as? NSNumber)?.integerValue
		let validYearly = rawYearly.flatMap { $0 > 0 ? $0 : nil }
		let storedDefaultDaily = (raw[ReadingGoalsStorageKeys.isDefaultDaily] as? NSNumber)?.boolValue ?? true
		let storedDefaultYearly = (raw[ReadingGoalsStorageKeys.isDefaultYearly] as? NSNumber)?.boolValue ?? true
		return ReadingGoals.State(
			streakDayGoal: validDaily ?? ReadingGoals.State.default.streakDayGoal,
			booksFinishedGoal: validYearly ?? ReadingGoals.State.default.booksFinishedGoal,
			isDefaultDailyReadingGoal: validDaily != nil ? storedDefaultDaily : true,
			isDefaultYearlyReadingGoal: validYearly != nil ? storedDefaultYearly : true
		)
	}

	public func saveState(_ state: ReadingGoals.State) {
		lock.lock()
		defer { lock.unlock() }
		let payload: [String: Any] = [
			ReadingGoalsStorageKeys.streakDayGoal: state.streakDayGoal,
			ReadingGoalsStorageKeys.booksFinishedGoal: state.booksFinishedGoal,
			ReadingGoalsStorageKeys.isDefaultDaily: state.isDefaultDailyReadingGoal,
			ReadingGoalsStorageKeys.isDefaultYearly: state.isDefaultYearlyReadingGoal,
		]
		localStore.set(payload, forKey: ReadingGoalsStorageKeys.root)
		syncStore.set(payload, forKey: ReadingGoalsStorageKeys.root)
		_ = syncStore.synchronize()
	}

	public func clearData() {
		lock.lock()
		defer { lock.unlock() }
		localStore.set(nil, forKey: ReadingGoalsStorageKeys.root)
		syncStore.set(nil, forKey: ReadingGoalsStorageKeys.root)
		_ = syncStore.synchronize()
	}
}

private final class ReadingGoalsObserverAdapter: ReadingGoalsStateObserving {
	private let container: ObservableContainer<ReadingGoals.StateChange>

	init(container: ObservableContainer<ReadingGoals.StateChange>) {
		self.container = container
	}

	func addObserver(
		_ observer: AnyObject,
		callback: @escaping (ObservableContainer<ReadingGoals.StateChange>.Event) -> Void
	) {
		container.addObserver(observer, callback: callback)
	}
}

public final class ReadingGoalsController: ReadingGoalsStateProvider, ReadingGoalsEventProcessor {
	private let mutationLock = NSLock()
	private let dataSource: ReadingGoalsDataSource
	private let container: MutableObservableContainer<ReadingGoals.StateChange>
	private let observerAdapter: ReadingGoalsObserverAdapter

	public init(dataSource: ReadingGoalsDataSource) {
		self.dataSource = dataSource
		let initial = dataSource.loadState()
		self.container = MutableObservableContainer(value: ReadingGoals.StateChange(state: initial))
		self.observerAdapter = ReadingGoalsObserverAdapter(container: self.container)
	}

	public var state: ReadingGoals.State {
		container.value.state
	}

	public var observable: ReadingGoalsStateObserving {
		observerAdapter
	}

	public func clearData() {
		mutationLock.lock()
		dataSource.clearData()
		let transition = container.replaceValue(ReadingGoals.StateChange(state: .default))
		mutationLock.unlock()
		if let transition {
			container.notifyChange(from: transition.oldValue, to: transition.newValue)
		}
	}

	public func changeDailyGoal(to value: Double) {
		guard value.isFinite, value > 0 else { return }
		mutationLock.lock()
		let cur = container.value.state
		let updated = ReadingGoals.State(
			streakDayGoal: value,
			booksFinishedGoal: cur.booksFinishedGoal,
			isDefaultDailyReadingGoal: false,
			isDefaultYearlyReadingGoal: cur.isDefaultYearlyReadingGoal
		)
		dataSource.saveState(updated)
		let transition = container.replaceValue(ReadingGoals.StateChange(state: updated))
		mutationLock.unlock()
		if let transition {
			container.notifyChange(from: transition.oldValue, to: transition.newValue)
		}
	}

	public func changeBooksFinishedGoal(to value: Int) {
		guard value > 0 else { return }
		mutationLock.lock()
		let cur = container.value.state
		let updated = ReadingGoals.State(
			streakDayGoal: cur.streakDayGoal,
			booksFinishedGoal: value,
			isDefaultDailyReadingGoal: cur.isDefaultDailyReadingGoal,
			isDefaultYearlyReadingGoal: false
		)
		dataSource.saveState(updated)
		let transition = container.replaceValue(ReadingGoals.StateChange(state: updated))
		mutationLock.unlock()
		if let transition {
			container.notifyChange(from: transition.oldValue, to: transition.newValue)
		}
	}
}
