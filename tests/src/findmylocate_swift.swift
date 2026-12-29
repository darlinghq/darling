// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import FindMyLocate

private final class FailureCounter: @unchecked Sendable {
	private let mutex: UnsafeMutablePointer<pthread_mutex_t>
	private var count = 0

	init() {
		mutex = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
		mutex.initialize(to: pthread_mutex_t())
		let rc = pthread_mutex_init(mutex, nil)
		precondition(rc == 0, "pthread_mutex_init failed: \(rc)")
	}

	deinit {
		pthread_mutex_destroy(mutex)
		mutex.deinitialize(count: 1)
		mutex.deallocate()
	}

	func recordFailure(_ msg: String) {
		pthread_mutex_lock(mutex)
		fputs("FAIL: \(msg)\n", stderr)
		count += 1
		pthread_mutex_unlock(mutex)
	}

	func total() -> Int {
		pthread_mutex_lock(mutex)
		defer { pthread_mutex_unlock(mutex) }
		return count
	}
}

private let failureCounter = FailureCounter()

private func check(_ cond: Bool, _ msg: String) {
	if !cond {
		failureCounter.recordFailure(msg)
	}
}

private func checkSymbols() {
	let path = "/System/Library/PrivateFrameworks/FindMyLocate.framework/Versions/A/FindMyLocate"
	guard let handle = dlopen(path, RTLD_NOW) else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen FindMyLocate failed: \(err)")
		return
	}
	defer { dlclose(handle) }

	let requiredSymbols = [
		"$s12FindMyLocate12ClientOriginO5otheryA2CmFWC",
		"$s12FindMyLocate12ClientOriginOMa",
		"$s12FindMyLocate13RequestOriginVMa",
		"$s12FindMyLocate13RequestOriginVyAcA06ClientE0OcfC",
		"$s12FindMyLocate18FriendStreamChangeO5addedyAcA0D0VcACmFWC",
		"$s12FindMyLocate18FriendStreamChangeO7removedyAcA0D0VcACmFWC",
		"$s12FindMyLocate18FriendStreamChangeOMa",
		"$s12FindMyLocate18FriendStreamChangeOMn",
		"$s12FindMyLocate20FriendshipExpirationO7foreveryA2CmFWC",
		"$s12FindMyLocate20FriendshipExpirationO7oneHouryA2CmFWC",
		"$s12FindMyLocate20FriendshipExpirationO8endOfDayyA2CmFWC",
		"$s12FindMyLocate20FriendshipExpirationOMa",
		"$s12FindMyLocate20FriendshipExpirationOMn",
		"$s12FindMyLocate20FriendshipExpirationOs23CustomStringConvertibleAAMc",
		"$s12FindMyLocate5FenceV13MonitorRegionV13maximumRadiusSdvgZ",
		"$s12FindMyLocate5FenceV13MonitorRegionV13minimumRadiusSdvgZ",
		"$s12FindMyLocate5FenceV5ErrorO10noMeDeviceyA2EmFWC",
		"$s12FindMyLocate5FenceV5ErrorO11errorDomainSSvgZ",
		"$s12FindMyLocate5FenceV5ErrorO16appUpgradeNeededyA2EmFWC",
		"$s12FindMyLocate5FenceV5ErrorO8rawValueSivg",
		"$s12FindMyLocate5FenceV5ErrorOMa",
		"$s12FindMyLocate5FenceV5ErrorOMn",
		"$s12FindMyLocate5FenceV5ErrorOSQAAMc",
		"$s12FindMyLocate6FriendV6handleAA6HandleVvg",
		"$s12FindMyLocate6FriendVMa",
		"$s12FindMyLocate6HandleV10identifierSSvg",
		"$s12FindMyLocate6HandleV10prettyNameSSSgvg",
		"$s12FindMyLocate6HandleV17contactIdentifierSSSgvg",
		"$s12FindMyLocate6HandleV2eeoiySbAC_ACtFZ",
		"$s12FindMyLocate6HandleV6withID06serverF015pushIdentifiers16expiresByGroupId07siblingI013favoriteOrderACSS_SSSgSaySSGSDySSSdGAkJtcfC",
		"$s12FindMyLocate6HandleV9hashValueSivg",
		"$s12FindMyLocate6HandleVMa",
		"$s12FindMyLocate6HandleVMn",
		"$s12FindMyLocate6HandleVs23CustomStringConvertibleAAMc",
		"$s12FindMyLocate6HandleVSHAAMc",
		"$s12FindMyLocate6HandleVSQAAMc",
		"$s12FindMyLocate7SessionC15latestLocations3for14includeAddress8clientIDSDyAA6HandleVAA8LocationVGSayAIG_SbAA06ClientK0VtYaKF",
		"$s12FindMyLocate7SessionC15latestLocations3for14includeAddress8clientIDSDyAA6HandleVAA8LocationVGSayAIG_SbAA06ClientK0VtYaKFTu",
		"$s12FindMyLocate7SessionC19stopUpdatingFriendsyyYaKF",
		"$s12FindMyLocate7SessionC19stopUpdatingFriendsyyYaKFTu",
		"$s12FindMyLocate7SessionC20startUpdatingFriends21receiveInitialUpdatesScSyAA18FriendStreamChangeOGSb_tYaKF",
		"$s12FindMyLocate7SessionC20startUpdatingFriends21receiveInitialUpdatesScSyAA18FriendStreamChangeOGSb_tYaKFTu",
		"$s12FindMyLocate7SessionC29friendsSharingLocationsWithMe6filterSayAA6FriendVGSbAGYbXE_tYaKF",
		"$s12FindMyLocate7SessionC29friendsSharingLocationsWithMe6filterSayAA6FriendVGSbAGYbXE_tYaKFTu",
		"$s12FindMyLocate7SessionC9locations3for14reverseGeocodeSDyAA6HandleVAA8LocationVGSayAHG_SbtYaKF",
		"$s12FindMyLocate7SessionC9locations3for14reverseGeocodeSDyAA6HandleVAA8LocationVGSayAHG_SbtYaKFTu",
		"$s12FindMyLocate7SessionCMa",
		"$s12FindMyLocate7SessionCMn",
		"$s12FindMyLocate7SessionCyAcA13RequestOriginVYacfc",
		"$s12FindMyLocate7SessionCyAcA13RequestOriginVYacfcTu",
		"$s12FindMyLocate8ClientIDV10identifier14connectionTypeACSSSg_AC010ConnectionH0OtcfC",
		"$s12FindMyLocate8ClientIDV14ConnectionTypeO3xpcyA2EmFWC",
		"$s12FindMyLocate8ClientIDV14ConnectionTypeOMa",
		"$s12FindMyLocate8ClientIDVMa",
		"$s12FindMyLocate8LocationV2eeoiySbAC_ACtFZ",
		"$s12FindMyLocate8LocationV8latitudeSdvg",
		"$s12FindMyLocate8LocationV9hashValueSivg",
		"$s12FindMyLocate8LocationV9longitudeSdvg",
		"$s12FindMyLocate8LocationV9timestampSdvg",
		"$s12FindMyLocate8LocationVMa",
		"$s12FindMyLocate8LocationVMn",
		"$s12FindMyLocate8LocationVs23CustomStringConvertibleAAMc",
	]

	for sym in requiredSymbols {
		check(dlsym(handle, sym) != nil, "missing symbol \(sym)")
	}
}

private func checkValueTypes() {
	let origin = RequestOrigin(.other)
	check(origin.origin == .other, "RequestOrigin preserves ClientOrigin.other")

	let clientID = ClientID(identifier: "com.example.client", connectionType: .xpc)
	check(clientID.identifier == "com.example.client", "ClientID.identifier")
	check(clientID.connectionType == .xpc, "ClientID.connectionType")

	let nilClientID = ClientID(identifier: nil, connectionType: .xpc)
	check(nilClientID.identifier == nil, "ClientID accepts nil identifier")

	let expDesc = Set([
		FriendshipExpiration.forever.description,
		FriendshipExpiration.oneHour.description,
		FriendshipExpiration.endOfDay.description,
	])
	check(expDesc.count == 3, "FriendshipExpiration descriptions distinct")
	check(expDesc.allSatisfy { !$0.isEmpty }, "FriendshipExpiration descriptions non-empty")

	let minR = Fence.MonitorRegion.minimumRadius
	let maxR = Fence.MonitorRegion.maximumRadius
	check(minR.isFinite && maxR.isFinite && minR > 0 && minR < maxR, "Fence.MonitorRegion radius bounds")

	check(Fence.Error.noMeDevice != Fence.Error.appUpgradeNeeded, "Fence.Error cases distinct")
	check(Fence.Error.noMeDevice.rawValue != Fence.Error.appUpgradeNeeded.rawValue, "Fence.Error rawValues distinct")
	check(Fence.Error(rawValue: Fence.Error.noMeDevice.rawValue) == .noMeDevice, "Fence.Error rawValue round-trip (noMeDevice)")
	check(Fence.Error(rawValue: Fence.Error.appUpgradeNeeded.rawValue) == .appUpgradeNeeded, "Fence.Error rawValue round-trip (appUpgradeNeeded)")
	check(Fence.Error(rawValue: -9999) == nil, "Fence.Error invalid rawValue returns nil")
	check(!Fence.Error.errorDomain.isEmpty, "Fence.Error.errorDomain non-empty")
	let asError: Error = Fence.Error.noMeDevice
	check((asError as? Fence.Error) == .noMeDevice, "Fence.Error conforms to Error")

	let h1 = Handle(
		withID: "alice@example.com",
		serverID: "srv-1",
		pushIdentifiers: ["push-a"],
		expiresByGroupId: ["grp-1": 1234.5],
		siblingIdentifiers: ["sib-1"],
		favoriteOrder: "1"
	)
	let h2 = Handle(
		withID: "alice@example.com",
		serverID: "srv-2",
		pushIdentifiers: [],
		expiresByGroupId: [:],
		siblingIdentifiers: [],
		favoriteOrder: nil
	)
	let h3 = Handle(
		withID: "bob@example.com",
		serverID: nil,
		pushIdentifiers: [],
		expiresByGroupId: [:],
		siblingIdentifiers: [],
		favoriteOrder: nil
	)
	check(h1.identifier == "alice@example.com", "Handle.identifier")
	check(h1.prettyName == nil, "Handle.prettyName default nil")
	check(h1.contactIdentifier == nil, "Handle.contactIdentifier default nil")
	check(h1 == h2, "Handle equality keys on identifier")
	check(h1 != h3, "Handle inequality on different identifier")
	check(h1.hashValue == h2.hashValue, "Equal handles share hashValue")
	check(Set([h1, h2, h3]).count == 2, "Handle works in Set")
	check(h1.description == "alice@example.com", "Handle.description falls back to identifier")

	let friend = Friend(handle: h1)
	check(friend.handle == h1, "Friend.handle")
	let added = FriendStreamChange.added(friend)
	let removed = FriendStreamChange.removed(friend)
	check(added != removed, "FriendStreamChange.added != .removed")

	let l1 = Location(latitude: 37.3349, longitude: -122.0090, timestamp: 1700000000.0)
	let l2 = Location(latitude: 37.3349, longitude: -122.0090, timestamp: 1700000000.0)
	let l3 = Location(latitude: 48.8566, longitude: 2.3522, timestamp: 1700000001.0)
	let lzPos = Location(latitude: 0.0, longitude: 0.0, timestamp: 0.0)
	let lzNeg = Location(latitude: -0.0, longitude: -0.0, timestamp: -0.0)
	check(l1.latitude == 37.3349 && l1.longitude == -122.0090 && l1.timestamp == 1700000000.0, "Location accessors")
	check(l1 == l2 && l1 != l3, "Location equality")
	check(l1.hashValue == l2.hashValue, "Equal locations share hashValue")
	check(lzPos == lzNeg && lzPos.hashValue == lzNeg.hashValue, "Location -0.0 and +0.0 agree on == and hashValue")
	check(Set([l1, l2, l3, lzPos, lzNeg]).count == 3, "Location works in Set")
	check(!l1.description.isEmpty, "Location.description non-empty")
}

private final class DoneSignal: @unchecked Sendable {
	private let mutex: UnsafeMutablePointer<pthread_mutex_t>
	private let cond: UnsafeMutablePointer<pthread_cond_t>
	private var done = false

	init() {
		mutex = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
		mutex.initialize(to: pthread_mutex_t())
		let mrc = pthread_mutex_init(mutex, nil)
		precondition(mrc == 0, "pthread_mutex_init failed: \(mrc)")

		cond = UnsafeMutablePointer<pthread_cond_t>.allocate(capacity: 1)
		cond.initialize(to: pthread_cond_t())
		let crc = pthread_cond_init(cond, nil)
		if crc != 0 {
			pthread_mutex_destroy(mutex)
			mutex.deinitialize(count: 1)
			mutex.deallocate()
			cond.deinitialize(count: 1)
			cond.deallocate()
			preconditionFailure("pthread_cond_init failed: \(crc)")
		}
	}

	deinit {
		pthread_cond_destroy(cond)
		cond.deinitialize(count: 1)
		cond.deallocate()
		pthread_mutex_destroy(mutex)
		mutex.deinitialize(count: 1)
		mutex.deallocate()
	}

	func signal() {
		pthread_mutex_lock(mutex)
		done = true
		pthread_cond_broadcast(cond)
		pthread_mutex_unlock(mutex)
	}

	func wait(timeoutSeconds: Int) -> Bool {
		pthread_mutex_lock(mutex)
		defer { pthread_mutex_unlock(mutex) }
		var tv = timeval()
		gettimeofday(&tv, nil)
		var ts = timespec(tv_sec: tv.tv_sec + timeoutSeconds, tv_nsec: Int(tv.tv_usec) * 1000)
		while !done {
			let rc = pthread_cond_timedwait(cond, mutex, &ts)
			if rc != 0 && rc != EINTR {
				return done
			}
		}
		return true
	}
}

private func checkSessionAsync() {
	let signal = DoneSignal()
	Task {
		let origin = RequestOrigin(.other)
		let session = await Session(origin)
		let handle = Handle(
			withID: "alice@example.com",
			serverID: nil,
			pushIdentifiers: [],
			expiresByGroupId: [:],
			siblingIdentifiers: [],
			favoriteOrder: nil
		)
		let clientID = ClientID(identifier: "com.example.test", connectionType: .xpc)

		do {
			let locs = try await session.locations(for: [handle], reverseGeocode: true)
			check(locs.isEmpty, "Session.locations returns empty dictionary")

			let latest = try await session.latestLocations(
				for: [handle],
				includeAddress: true,
				clientID: clientID
			)
			check(latest.isEmpty, "Session.latestLocations returns empty dictionary")

			let friends = try await session.friendsSharingLocationsWithMe { _ in true }
			check(friends.isEmpty, "Session.friendsSharingLocationsWithMe returns empty array")

			// Two concurrent streams should both terminate cleanly on one stopUpdatingFriends().
			let stream1 = try await session.startUpdatingFriends(receiveInitialUpdates: true)
			let stream2 = try await session.startUpdatingFriends(receiveInitialUpdates: false)
			let consumer1 = Task { () -> Int in
				var count = 0
				for await _ in stream1 {
					count += 1
				}
				return count
			}
			let consumer2 = Task { () -> Int in
				var count = 0
				for await _ in stream2 {
					count += 1
				}
				return count
			}
			try await session.stopUpdatingFriends()
			let received1 = await consumer1.value
			let received2 = await consumer2.value
			check(received1 == 0 && received2 == 0, "stopUpdatingFriends terminates multiple friend streams cleanly")

			// Repeated stopUpdatingFriends() must be idempotent.
			try await session.stopUpdatingFriends()

			// Cancelling a consumer early exercises per-stream onTermination cleanup while Session lives.
			let cancelStream = try await session.startUpdatingFriends(receiveInitialUpdates: false)
			let cancelledConsumer = Task { () -> Int in
				var count = 0
				for await _ in cancelStream {
					count += 1
				}
				return count
			}
			cancelledConsumer.cancel()
			let cancelledCount = await cancelledConsumer.value
			check(cancelledCount == 0, "cancelled consumer exits stream cleanly")
			try await session.stopUpdatingFriends()

			// Verify Session.deinit also finishes active streams without hanging.
			let deinitConsumer: Task<Int, Never>
			do {
				let tempSession = await Session(origin)
				let tempStream = try await tempSession.startUpdatingFriends(receiveInitialUpdates: false)
				deinitConsumer = Task {
					var count = 0
					for await _ in tempStream {
						count += 1
					}
					return count
				}
			}
			let deinitReceived = await deinitConsumer.value
			check(deinitReceived == 0, "Session.deinit terminates active friend stream")
		} catch {
			check(false, "Session async call threw unexpectedly: \(error)")
		}
		signal.signal()
	}

	check(signal.wait(timeoutSeconds: 15), "Session async test completed before timeout")
}

checkSymbols()
checkValueTypes()
checkSessionAsync()

let totalFailures = failureCounter.total()
if totalFailures != 0 {
	fputs("FAIL findmylocate_swift: \(totalFailures) failure(s)\n", stderr)
	exit(1)
}
print("PASS findmylocate_swift")
