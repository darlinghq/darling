// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Reading history value types, CRDT model, update payload, and protocols for BookDataStore.
// GUESS throughout where inferred from dynamic import tables.

import Coherence
@preconcurrency import Foundation

public struct ReadingHistoryDay: Equatable, Hashable, Sendable {
	public var readingTime: Int
	public var goal: Int

	public var isStreakDay: Bool {
		goal > 0 && readingTime >= goal
	}

	public init(readingTime: Int = 0, goal: Int = 300) {
		self.readingTime = max(0, readingTime)
		self.goal = max(0, goal)
	}
}

public struct ReadingHistoryModel: CRStruct_0, CRStruct_Base, CustomStringConvertible {
	public typealias ObservableDifference = Void

	public struct DayKey: Equatable, Hashable, Comparable, Sendable {
		public let year: Int
		public let month: Int
		public let day: Int

		public init(_ date: Date) {
			guard date.timeIntervalSinceReferenceDate.isFinite else {
				self.year = 1970
				self.month = 1
				self.day = 1
				return
			}
			var cal = Calendar(identifier: .gregorian)
			cal.timeZone = TimeZone(secondsFromGMT: 0) ?? .current
			let comps = cal.dateComponents([.year, .month, .day], from: date)
			self.year = comps.year ?? 1970
			self.month = comps.month ?? 1
			self.day = comps.day ?? 1
		}

		internal init(year: Int, month: Int, day: Int) {
			self.year = year
			self.month = month
			self.day = day
		}

		public static func == (lhs: DayKey, rhs: DayKey) -> Bool {
			lhs.year == rhs.year && lhs.month == rhs.month && lhs.day == rhs.day
		}

		public static func < (lhs: DayKey, rhs: DayKey) -> Bool {
			if lhs.year != rhs.year { return lhs.year < rhs.year }
			if lhs.month != rhs.month { return lhs.month < rhs.month }
			return lhs.day < rhs.day
		}

		public func isTheDayBefore(_ other: DayKey) -> Bool {
			guard let selfDate = toDate(), let otherDate = other.toDate() else {
				return false
			}
			var cal = Calendar(identifier: .gregorian)
			cal.timeZone = TimeZone(secondsFromGMT: 0) ?? .current
			guard let next = cal.date(byAdding: .day, value: 1, to: selfDate) else {
				return false
			}
			return DayKey(next) == other && otherDate > selfDate
		}

		internal func toDate() -> Date? {
			var cal = Calendar(identifier: .gregorian)
			cal.timeZone = TimeZone(secondsFromGMT: 0) ?? .current
			return cal.date(from: DateComponents(year: year, month: month, day: day))
		}

		internal var isoString: String {
			String(format: "%04d-%02d-%02d", year, month, day)
		}
	}

	public var additionalFields: [String: AnyCRDT] = [:]
	public var days: [DayKey: ReadingHistoryDay] = [:]
	internal var clearEpoch: UInt64 = 0
	internal var dayEpochs: [DayKey: UInt64] = [:]

	public init() {}

	public var description: String {
		"ReadingHistoryModel(days: \(days.count))"
	}

	public static func == (lhs: ReadingHistoryModel, rhs: ReadingHistoryModel) -> Bool {
		lhs.days == rhs.days
			&& lhs.additionalFields == rhs.additionalFields
			&& lhs.clearEpoch == rhs.clearEpoch
			&& lhs.dayEpochs == rhs.dayEpochs
	}

	public func hasDelta(from other: ReadingHistoryModel) -> Bool {
		self != other
	}

	private static func readBoundedCount(_ container: CRDecoder.CRValueContainer) throws -> Int {
		let raw = try container.decode(Int64.self)
		guard raw >= 0 && raw <= 1_000_000 else {
			throw CRCodingError.invalidData
		}
		return Int(raw)
	}

	public init(from decoder: CRDecoder) throws {
		self.init()
		let container = try decoder.valueContainer()
		let epochRaw = try container.decode(Int64.self)
		self.clearEpoch = UInt64(bitPattern: epochRaw)
		let dayCount = try Self.readBoundedCount(container)
		for _ in 0..<dayCount {
			let y = Int(try container.decode(Int64.self))
			let m = Int(try container.decode(Int64.self))
			let d = Int(try container.decode(Int64.self))
			let rt = Int(try container.decode(Int64.self))
			let goal = Int(try container.decode(Int64.self))
			self.days[DayKey(year: y, month: m, day: d)] = ReadingHistoryDay(readingTime: rt, goal: goal)
		}
		let epochCount = try Self.readBoundedCount(container)
		for _ in 0..<epochCount {
			let y = Int(try container.decode(Int64.self))
			let m = Int(try container.decode(Int64.self))
			let d = Int(try container.decode(Int64.self))
			let ep = UInt64(bitPattern: try container.decode(Int64.self))
			self.dayEpochs[DayKey(year: y, month: m, day: d)] = ep
		}
		let extraCount = try Self.readBoundedCount(container)
		for _ in 0..<extraCount {
			let k = try container.decode(String.self)
			self.additionalFields[k] = try AnyCRDT(from: decoder)
		}
	}

	public func encode(to encoder: CREncoder) throws {
		willEncode()
		let container = try encoder.valueContainer()
		try container.encode(Int64(bitPattern: clearEpoch))
		let sortedDays = days.keys.sorted()
		try container.encode(Int64(sortedDays.count))
		for key in sortedDays {
			let entry = days[key]!
			try container.encode(Int64(key.year))
			try container.encode(Int64(key.month))
			try container.encode(Int64(key.day))
			try container.encode(Int64(entry.readingTime))
			try container.encode(Int64(entry.goal))
		}
		let sortedEpochs = dayEpochs.keys.sorted()
		try container.encode(Int64(sortedEpochs.count))
		for key in sortedEpochs {
			try container.encode(Int64(key.year))
			try container.encode(Int64(key.month))
			try container.encode(Int64(key.day))
			try container.encode(Int64(bitPattern: dayEpochs[key]!))
		}
		let sortedExtra = additionalFields.keys.sorted()
		try container.encode(Int64(sortedExtra.count))
		for k in sortedExtra {
			try container.encode(k)
			try additionalFields[k]!.encode(to: encoder)
		}
	}

	public mutating func merge(_ other: Self) {
		_ = merge(other) as MergeResult
	}

	public mutating func merge(_ other: Self) -> MergeResult {
		var changed = false
		if other.clearEpoch > clearEpoch {
			clearEpoch = other.clearEpoch
			for key in Array(days.keys) where (dayEpochs[key] ?? 0) < clearEpoch {
				days.removeValue(forKey: key)
				dayEpochs.removeValue(forKey: key)
				changed = true
			}
			changed = true
		}
		let allKeys = Set(days.keys).union(other.days.keys).union(dayEpochs.keys).union(other.dayEpochs.keys)
		for key in allKeys {
			let selfEp = max(dayEpochs[key] ?? 0, clearEpoch)
			let otherEp = max(other.dayEpochs[key] ?? 0, other.clearEpoch)
			if otherEp > selfEp {
				dayEpochs[key] = otherEp
				if let otherDay = other.days[key] {
					if days[key] != otherDay {
						days[key] = otherDay
						changed = true
					}
				} else if days.removeValue(forKey: key) != nil {
					changed = true
				}
			} else if otherEp == selfEp, let otherDay = other.days[key] {
				if let existing = days[key] {
					let merged = ReadingHistoryDay(
						readingTime: max(existing.readingTime, otherDay.readingTime),
						goal: max(existing.goal, otherDay.goal)
					)
					if merged != existing {
						days[key] = merged
						changed = true
					}
				} else {
					days[key] = otherDay
					changed = true
				}
			}
		}
		for (k, v) in other.additionalFields {
			if var cur = additionalFields[k] {
				let res: MergeResult = cur.merge(v)
				additionalFields[k] = cur
				if res.changed { changed = true }
			} else {
				additionalFields[k] = v
				changed = true
			}
		}
		for key in Array(dayEpochs.keys) where (dayEpochs[key] ?? 0) <= clearEpoch {
			dayEpochs.removeValue(forKey: key)
		}
		didMerge()
		return MergeResult(changed: changed)
	}
}

public enum ReadingHistory {
	public enum UserDefaults {
		// GUESS: UserDefaults key name for reading session start offset.
		public static let sessionStartOffset: String = "BDSReadingHistorySessionStartOffset"
	}

	public enum Notification {
		public struct ClearToday: Equatable, Hashable, Sendable {
			public init() {}
		}

		public struct AddFakeSession: Equatable, Hashable, Sendable {
			public let date: Date
			public let duration: Double

			public init(date: Date, duration: Double) {
				self.date = date
				self.duration = duration
			}
		}

		public struct PlaceholderStreakDayGoalNeedsUpdate: Equatable, Hashable, Sendable {
			public init() {}
		}
	}

	public struct Day: Equatable, Hashable, Sendable {
		public let readingTime: Int
		public let goal: Int
		public let isStreakDay: Bool

		public init(readingTime: Int, goal: Int, isStreakDay: Bool) {
			self.readingTime = readingTime
			self.goal = goal
			self.isStreakDay = isStreakDay
		}
	}

	public struct DayEntry: Equatable, Hashable, Sendable {
		public let date: String
		public let day: Day

		public init(date: String, day: Day) {
			self.date = date
			self.day = day
		}
	}

	public struct Streak: Equatable, Hashable, Sendable {
		public let length: Int
		public let endDate: Date

		public init(length: Int, endDate: Date) {
			self.length = length
			self.endDate = endDate
		}
	}

	public struct State: Equatable, Hashable, Sendable {
		public let today: Day
		public let readingHistory: [DayEntry]
		public let currentStreak: Int
		public let longestStreak: Streak?

		public init(today: Day, readingHistory: [DayEntry], currentStreak: Int, longestStreak: Streak?) {
			self.today = today
			self.readingHistory = readingHistory
			self.currentStreak = currentStreak
			self.longestStreak = longestStreak
		}
	}

	public struct ModelSnapshot: Equatable {
		public struct ModelValues: Equatable {
			public let readingDay: Day?
			public let longestStreak: Streak?

			public init(readingDay: Day?, longestStreak: Streak?) {
				self.readingDay = readingDay
				self.longestStreak = longestStreak
			}
		}

		public let loaded: ModelState<ReadingHistoryModel>.LoadedState
		public let lastSource: ModelState<ReadingHistoryModel>.Source
		public let modelValues: ModelValues
		public let remoteModelValues: ModelValues?

		public init(
			loaded: ModelState<ReadingHistoryModel>.LoadedState,
			lastSource: ModelState<ReadingHistoryModel>.Source,
			modelValues: ModelValues,
			remoteModelValues: ModelValues?
		) {
			self.loaded = loaded
			self.lastSource = lastSource
			self.modelValues = modelValues
			self.remoteModelValues = remoteModelValues
		}
	}
}

public final class ReadingHistoryUpdate {
	public let days: [Date: ReadingHistoryDay]
	public let crdtContext: CRContext
	public let editGeneration: Int

	public init(days: [Date: ReadingHistoryDay], crdtContext: CRContext, editGeneration: Int) {
		self.days = days
		self.crdtContext = crdtContext
		self.editGeneration = editGeneration
	}
}

public protocol ReadingHistoryModelProvider {
	var observable: ObservableContainer<ModelState<ReadingHistoryModel>> { get }
	var enableCloudSync: Bool { get set }
	var model: ReadingHistoryModel { get }
	func sync(_ model: ReadingHistoryModel) throws
}

public protocol ReadingHistoryUpdateCollecting: AnyObject {
	func readingTimeDidIncrement(date: Date, day: ReadingHistoryDay)
}

public protocol ReadingHistoryDataSourceReader {
	func readingHistory(range: (start: Date, end: Date)) -> [ReadingHistory.DayEntry]
	func readingHistoryModelSnapshot(currentTime: Date) -> ReadingHistory.ModelSnapshot
	func readingHistoryDay(for date: Date) -> ReadingHistory.Day
	func readingHistoryState(range: (start: Date, end: Date), currentTime: Date) -> ReadingHistory.State
}

public protocol ReadingHistoryDataSourceActions {
	func clearData()
	func clearToday()
	func increment(date: Date, by seconds: Int)
}

public protocol ReadingHistoryDataSourceObservable {
	func addObserver(_ observer: AnyObject, modelChange: @escaping () -> Void)
}

public protocol ReadingHistoryDataSource:
	ReadingHistoryDataSourceReader,
	ReadingHistoryDataSourceActions,
	ReadingHistoryDataSourceObservable {}
