// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import BookDataStore
import BookDataStoreShim
import Coherence
import Darwin
import Foundation
import InternalSwiftProtobuf
import os

final class InMemoryGoalStore: ReadingGoalCloudDataStoreProtocol {
	static var didChangeExternallyNotification: Notification.Name {
		Notification.Name("InMemoryGoalStoreDidChangeExternally")
	}
	var storage: [String: [String: Any]] = [:]
	var syncCount = 0

	func dictionary(forKey key: String) -> [String: Any]? {
		storage[key]
	}

	func set(_ value: [String: Any]?, forKey key: String) {
		if let value {
			storage[key] = value
		} else {
			storage.removeValue(forKey: key)
		}
	}

	func synchronize() -> Bool {
		syncCount += 1
		return true
	}
}

final class TestFileSyncDelegate: CRDTModelFileSyncManagerDelegate {
	var savedVersions: [CRDTModelSyncVersion] = []
	func modelDidSave(syncVersion: CRDTModelSyncVersion) {
		savedVersions.append(syncVersion)
	}
}

final class MergingHistoryModelProvider: ReadingHistoryModelProvider {
	let syncManager = CRDTModelSyncManager<ReadingHistoryModel>()
	var enableCloudSync: Bool {
		get { syncManager.enableCloudSync }
		set { syncManager.enableCloudSync = newValue }
	}
	var observable: ObservableContainer<ModelState<ReadingHistoryModel>> { syncManager.observable }
	var model: ReadingHistoryModel { syncManager.model }

	func sync(_ model: ReadingHistoryModel) throws {
		try syncManager.sync(model)
	}
}

final class NonFiniteGoalProvider: ReadingGoalsStateProvider {
	let state = ReadingGoals.State(
		streakDayGoal: .infinity,
		booksFinishedGoal: 3,
		isDefaultDailyReadingGoal: false,
		isDefaultYearlyReadingGoal: true
	)
	let dummyObs = DummyGoalsObs()
	var observable: ReadingGoalsStateObserving { dummyObs }
}

final class DummyGoalsObs: ReadingGoalsStateObserving {
	func addObserver(_ observer: AnyObject, callback: @escaping (ObservableContainer<ReadingGoals.StateChange>.Event) -> Void) {}
}

final class TestUpdateCollector: ReadingHistoryUpdateCollecting {
	var increments: [(Date, ReadingHistoryDay)] = []
	func readingTimeDidIncrement(date: Date, day: ReadingHistoryDay) {
		increments.append((date, day))
	}
}

final class ObserverBox {}

@main
struct BookDataStoreAPITest {
	static var passed = 0
	static var failed = 0

	static func check(_ cond: Bool, _ msg: String) {
		if cond {
			passed += 1
		} else {
			failed += 1
			fputs("FAIL: \(msg)\n", stderr)
		}
	}

	static func main() {
		// 1. ObjC classes and C exports
		let ds1 = BCCloudDataSource.shared()
		let ds2 = CRDTModelSyncManager<ReadingHistoryModel>.defaultDataSource
		check(ds1 === ds2, "CRDTModelSyncManager.defaultDataSource returns shared BCCloudDataSource")
		let txProvider = BDSOSTransactionProvider()
		check(txProvider.createTransaction(withName: "test") != nil, "BDSOSTransactionProvider creates transaction")
		check(BCCloudSecureUserDataManagerChanged == "BCCloudSecureUserDataManagerChanged", "C constant BCCloudSecureUserDataManagerChanged")
		check(kBCCloudKitZoneReadingStatistics == "kBCCloudKitZoneReadingStatistics", "C constant kBCCloudKitZoneReadingStatistics")
		check(BDSXPCNotificationsEnabled() == false, "BDSXPCNotificationsEnabled returns false")
		check(BCAnnotationsProtoBookReadFrom(nil, nil) == false, "BCAnnotationsProtoBookReadFrom returns false")
		_ = BDSCloudKitLog()
		_ = BDSCloudKitAudiobookLog()
		_ = OSLog.readingActivity

		// 2. Protobuf models & all 5 OneOf_Params cases + InternalSwiftProtobuf.Message round-trip
		check(MarkedAsFinishedMechanism(rawValue: 0) == .unknown, "MarkedAsFinishedMechanism raw 0")
		check(MarkedAsFinishedMechanism(rawValue: 1) == .manually, "MarkedAsFinishedMechanism raw 1")
		check(MarkedAsFinishedMechanism(rawValue: 2) == .automatically, "MarkedAsFinishedMechanism raw 2")
		check(MarkedAsFinishedMechanism(rawValue: 99) == .UNRECOGNIZED(99), "MarkedAsFinishedMechanism UNRECOGNIZED")

		var cfg = PBPropertyConfiguration()
		cfg.eventName = "book_read"
		cfg.recordType = 2
		cfg.countLimit = 100
		cfg.ageToExpire = 86400

		var vRead = PBPropertyValue()
		check(!vRead.hasIdentifier, "PBPropertyValue.hasIdentifier false initially")
		vRead.identifier = "item-1"
		check(vRead.hasIdentifier && vRead.identifier == "item-1", "PBPropertyValue.identifier sets hasIdentifier")
		vRead.assetID = 123456
		vRead.createdAt = Google_Protobuf_Timestamp(seconds: 1_700_000_000, nanos: 0)
		var readParams = PBPropertyBookReadParams()
		readParams.isSample = false
		readParams.progress = 0.75
		vRead.bookReadParams = readParams

		var vFloat = PBPropertyValue()
		var fp = PBPropertySingleFloatParam()
		fp.value = 3.5
		vFloat.floatParam = fp

		var vImp = PBPropertyValue()
		var imp = PBPropertyBookImpressionParam()
		imp.wasRecommendedByBooksPersonalization = true
		vImp.bookImpressionParam = imp

		var vFin = PBPropertyValue()
		var fin = PBPropertyMarkedAsFinishedParam()
		fin.value = .manually
		vFin.markedAsFinishedParam = fin

		var vNone = PBPropertyValue()
		vNone.params = .noParams(PBPropertyNoParams())

		var bundle = PBPropertyBundle()
		bundle.configuration = cfg
		bundle.propertyValues = [vRead, vFloat, vImp, vFin, vNone]

		var slice = PBPropertyTimeSlice()
		slice.startOfTimeSlice = Google_Protobuf_Timestamp(seconds: 1_700_000_000, nanos: 0)
		slice.propertyBundles.append(bundle)

		do {
			let bytes: [UInt8] = try slice.serializedBytes()
			let decoded = try PBPropertyTimeSlice(serializedBytes: bytes)
			check(decoded == slice, "PBPropertyTimeSlice protobuf binary round-trip across all 5 OneOf_Params")
			check(decoded.propertyBundles.first?.propertyValues.count == 5, "Decoded all 5 propertyValues")
		} catch {
			check(false, "PBPropertyTimeSlice protobuf round-trip failed: \(error)")
		}

		// 3. ObservableContainer & reentrant MutableObservableContainer.mutate
		let box = MutableObservableContainer(value: 10)
		var seenEvents: [Int] = []
		let token = box.observe { event in seenEvents.append(event.currentValue) }
		check(seenEvents == [10], "ObservableContainer.observe delivers initial value")
		box.mutate { $0 = 10 }
		check(seenEvents == [10], "MutableObservableContainer.mutate ignores no-op change")
		box.mutate { cur in
			let snapshotVal = box.value // reentrant read inside mutate must not deadlock or trap
			cur = snapshotVal + 15
		}
		check(seenEvents == [10, 25], "MutableObservableContainer.mutate allows reentrant read and notifies")
		token.cancel()
		box.mutate { $0 = 40 }
		check(seenEvents == [10, 25], "ObservationToken.cancel stops notifications")

		// 4. ReadingHistoryModel CRDT equality, merge, serializedData round-trip & CRDTModelSyncManager observer
		var utcCal = Calendar(identifier: .gregorian)
		utcCal.timeZone = TimeZone(secondsFromGMT: 0)!
		let d1 = utcCal.date(from: DateComponents(year: 2024, month: 2, day: 28, hour: 12))!
		let d2 = utcCal.date(from: DateComponents(year: 2024, month: 2, day: 29, hour: 12))!
		let d3 = utcCal.date(from: DateComponents(year: 2024, month: 3, day: 1, hour: 12))!
		let dFuture = utcCal.date(from: DateComponents(year: 2024, month: 3, day: 5, hour: 12))!

		var mA = ReadingHistoryModel()
		let mB = ReadingHistoryModel()
		check(mA == mB && !mA.hasDelta(from: mB), "Empty ReadingHistoryModel equal")
		mA.days[ReadingHistoryModel.DayKey(d1)] = ReadingHistoryDay(readingTime: 400, goal: 300)
		check(mA != mB && mA.hasDelta(from: mB), "ReadingHistoryModel == and hasDelta detect days diff")

		do {
			let data = try mA.serializedData(CRContext.newTransientContext(), version: .version2)
			let decodedModel = try ReadingHistoryModel(serializedData: data)
			check(decodedModel == mA, "ReadingHistoryModel CRDT serializedData round-trip preserves days")
		} catch {
			check(false, "ReadingHistoryModel CRDT serializedData failed: \(error)")
		}

		check(ModelState<ReadingHistoryModel>.LoadedState.ready == .ready, "ModelState.LoadedState.ready Equatable")
		check(ModelState<ReadingHistoryModel>.Source.remote.description == "remote", "ModelState.Source.description")

		let syncMgr = CRDTModelSyncManager<ReadingHistoryModel>()
		var syncEvents = 0
		let syncTok = syncMgr.observable.observe { _ in syncEvents += 1 }
		try? syncMgr.sync(mA)
		check(syncEvents == 2 && syncMgr.model == mA, "CRDTModelSyncManager.sync notifies observer when days change")
		syncTok.cancel()

		let fileDelegate = TestFileSyncDelegate()
		let fileMgr = CRDTModelFileSyncManager<ReadingHistoryModel>(
			clientName: "test-client",
			groupContext: false,
			transactionProvider: txProvider,
			delegate: fileDelegate
		)
		fileMgr.disableReadingInBackground = true
		fileMgr.resume()
		var syncCompleted = false
		fileMgr.syncAfterLoaded(mA, isRemote: true) { syncCompleted = true }
		check(syncCompleted && fileDelegate.savedVersions.count == 1, "CRDTModelFileSyncManager.syncAfterLoaded notifies delegate")
		check((try? fileDelegate.savedVersions[0].serializedData()) != nil, "CRDTModelSyncVersion.serializedData works")

		let localMgr = CRDTModelLocalFileManager<ReadingHistoryModel>(clientName: "local", delegate: nil)
		try? localMgr.sync(mA, isRemote: false)
		check(localMgr.model == mA && localMgr.observable.value.source == .local, "CRDTModelLocalFileManager.sync merges model")

		// 5. ReadingGoalsDataStore & ReadingGoalsController
		check(ReadingGoals.Goal(rawValue: 0) == .daily && ReadingGoals.Goal(rawValue: 1) == .yearly, "ReadingGoals.Goal rawValues")
		let localGoals = InMemoryGoalStore()
		let cloudGoals = InMemoryGoalStore()
		let goalsDS = ReadingGoalsDataStore(localStore: localGoals, syncStore: cloudGoals)
		let goalsCtrl = ReadingGoalsController(dataSource: goalsDS)
		check(goalsCtrl.state == .default, "ReadingGoalsController starts with default state")

		let goalObsOwner = ObserverBox()
		var observedDailyGoals: [Double] = []
		goalsCtrl.observable.addObserver(goalObsOwner) { event in
			observedDailyGoals.append(event.currentValue.state.streakDayGoal)
		}
		goalsCtrl.changeDailyGoal(to: 900.0)
		goalsCtrl.changeBooksFinishedGoal(to: 12)
		check(goalsCtrl.state.streakDayGoal == 900.0 && !goalsCtrl.state.isDefaultDailyReadingGoal, "changeDailyGoal updates state")
		check(goalsCtrl.state.booksFinishedGoal == 12 && !goalsCtrl.state.isDefaultYearlyReadingGoal, "changeBooksFinishedGoal updates state")
		check(observedDailyGoals.last == 900.0 && cloudGoals.syncCount >= 2, "ReadingGoalsController notifies and syncs")
		goalsCtrl.clearData()
		check(goalsCtrl.state == .default, "ReadingGoalsController.clearData resets to default")
		ReadingGoalsDataStore.clearCachedData(in: localGoals)

		// 6. DayKey & ReadingHistoryDataStore backed by CRDT merging provider
		let k1 = ReadingHistoryModel.DayKey(d1)
		let k2 = ReadingHistoryModel.DayKey(d2)
		let k3 = ReadingHistoryModel.DayKey(d3)
		check(k1.isTheDayBefore(k2) && k2.isTheDayBefore(k3) && !k1.isTheDayBefore(k3), "DayKey.isTheDayBefore leap year boundaries")
		let badKey = ReadingHistoryModel.DayKey(Date(timeIntervalSinceReferenceDate: .nan))
		check(badKey.year == 1970, "DayKey handles non-finite Date safely")

		let mergingProvider = MergingHistoryModelProvider()
		let collector = TestUpdateCollector()
		let suiteName = "com.darling.test.bookdatastore.\(UUID().uuidString)"
		let defaults = Foundation.UserDefaults(suiteName: suiteName) ?? .standard
		let historyStore = ReadingHistoryDataStore(
			goals: goalsCtrl,
			modelProvider: mergingProvider,
			transactionProvider: txProvider,
			config: ReadingHistoryDataStore.Config(dataPruningEnabled: false, historicalMonthsToKeep: 12),
			userDefaults: defaults,
			currentDate: { d3 }
		)
		historyStore.updateCollector = collector
		let histObsOwner = ObserverBox()
		var histChangeCount = 0
		historyStore.addObserver(histObsOwner) { histChangeCount += 1 }

		historyStore.increment(date: d1, by: 350)
		historyStore.increment(date: d2, by: 400)
		historyStore.increment(date: d3, by: 300)
		// Add a future streak entry to verify it does not break currentStreak at d3.
		historyStore.increment(date: dFuture, by: 500)
		check(collector.increments.count == 4 && histChangeCount == 4, "ReadingHistoryDataStore increments and notifies")

		let state = historyStore.readingHistoryState(range: (start: d1, end: d3), currentTime: d3)
		check(state.readingHistory.count == 3, "readingHistory(range:) returns 3 entries")
		check(state.currentStreak == 3, "currentStreak ignores future entries past currentTime")
		check(state.longestStreak?.length == 3, "longestStreak computes 3-day streak")

		let snapshot = historyStore.readingHistoryModelSnapshot(currentTime: d3)
		check(snapshot.loaded == .ready && snapshot.lastSource == .local, "readingHistoryModelSnapshot reflects state")

		// Verify clearToday and clearData work through the merging CRDT provider!
		historyStore.clearToday()
		check(historyStore.readingHistoryDay(for: d3).readingTime == 0, "clearToday resets today through merging CRDT provider")
		historyStore.clearData()
		check(historyStore.readingHistory(range: (start: d1, end: dFuture)).isEmpty, "clearData clears all entries through merging CRDT provider")

		// Saturating Int.max increment + non-finite goal provider safety
		let infStore = ReadingHistoryDataStore(
			goals: NonFiniteGoalProvider(),
			modelProvider: MergingHistoryModelProvider(),
			transactionProvider: txProvider,
			config: ReadingHistoryDataStore.Config(dataPruningEnabled: false, historicalMonthsToKeep: 0),
			userDefaults: defaults,
			currentDate: { d3 }
		)
		infStore.increment(date: d3, by: Int.max - 5)
		infStore.increment(date: d3, by: 100)
		check(infStore.readingHistoryDay(for: d3).readingTime == Int.max, "increment saturates instead of overflowing")
		defaults.removePersistentDomain(forName: suiteName)

		let update = ReadingHistoryUpdate(days: [d1: ReadingHistoryDay(readingTime: 120, goal: 300)], crdtContext: CRContext.newTransientContext(), editGeneration: 1)
		check(update.editGeneration == 1 && !ReadingHistory.UserDefaults.sessionStartOffset.isEmpty, "ReadingHistoryUpdate and UserDefaults key")

		if failed == 0 {
			print("PASS \(passed) checks")
		} else {
			print("FAIL \(failed) of \(passed + failed) checks")
		}
		exit(failed == 0 ? 0 : 1)
	}
}
