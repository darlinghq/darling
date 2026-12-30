// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Swift value types of CallHistory.framework (unmeasured on macOS 26; verifies
// ABI exports, Equatable/Hashable/CustomStringConvertible, and field round-trips).

import CallHistory
#if canImport(CallHistoryShims)
import CallHistoryShims
#endif
import Foundation

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

@main struct Test {
	static func main() {
		expect(ServiceProvider.faceTime == .faceTime && ServiceProvider.faceTime != .telephony
			&& Set<ServiceProvider>([.faceTime, .faceTime, .telephony, .unknown]).count == 3,
			"ServiceProvider Equatable/Hashable")
		let pred1 = CallPredicate.serviceProviders([.faceTime, .telephony])
		let pred2 = CallPredicate.serviceProviders([.faceTime])
		expect(pred1 == .serviceProviders([.faceTime, .telephony]) && pred1 != pred2
			&& Set([pred1, pred1, pred2]).count == 2, "CallPredicate Equatable/Hashable")
		let req1 = CallFetchRequest(predicate: pred1, originatingBundleID: "com.example.test")
		let req1Copy = CallFetchRequest(predicate: pred1, originatingBundleID: "com.example.test")
		let req2 = CallFetchRequest(predicate: pred1, originatingBundleID: nil)
		expect(req1.predicate == pred1 && req2.predicate == pred1
			&& req1.originatingBundleID == "com.example.test" && req2.originatingBundleID == nil
			&& req1 == req1Copy && req1 != req2 && Set([req1, req1Copy, req2]).count == 2,
			"CallFetchRequest stores fields and conforms to Equatable/Hashable")

		expect(Set<CallStatus>([.connectedOutgoing, .missed, .cancelled, .unknown, .missed]).count == 4,
			"CallStatus 4 distinct Hashable cases")
		expect(Set<HandleType>([.phoneNumber, .emailAddress, .generic, .unknown, .generic]).count == 4,
			"HandleType 4 distinct Hashable cases")
		expect(Set<EmergencyMediaType>([.image, .video, .image]).count == 2,
			"EmergencyMediaType 2 distinct Hashable cases")
		expect(VerificationStatus.passed != .unknown && Set([VerificationStatus.passed, .unknown, .passed]).count == 2,
			"VerificationStatus distinct Hashable cases")
		expect(CallerIDAvailability.blocked != .available
			&& Set([CallerIDAvailability.blocked, .available, .blocked]).count == 2,
			"CallerIDAvailability distinct Hashable cases")
		expect(Set<TTYType>([.none, .relay, .direct, .relay]).count == 3, "TTYType 3 distinct Hashable cases")
		expect(Set<MediaType>([.audio, .video, .unknown, .audio]).count == 3, "MediaType 3 distinct Hashable cases")

		let emImg = EmergencyMediaItem(mediaType: .image)
		let emVid = EmergencyMediaItem(mediaType: .video)
		expect(emVid.mediaType == .video && emVid == EmergencyMediaItem(mediaType: .video)
			&& emVid != emImg && Set([emImg, emVid, EmergencyMediaItem(mediaType: .video)]).count == 2,
			"EmergencyMediaItem Equatable/Hashable")

		// Default CHHandle() instances must still deduplicate by Swift value fields.
		let h1 = Handle(type: .phoneNumber, value: "+15555550100", normalizedValue: "+15555550100")
		let h2 = Handle(type: .phoneNumber, value: "+15555550100", normalizedValue: "+15555550100")
		expect(h1 == h2 && Set([h1, h2]).count == 1, "Handle default-CHHandle value Equatable/Hashable")
		expect(h1 != Handle(type: .emailAddress, value: "+15555550100", normalizedValue: "+15555550100")
			&& h1 != Handle(type: .phoneNumber, value: "+15555550101", normalizedValue: "+15555550100")
			&& h1 != Handle(type: .phoneNumber, value: "+15555550100", normalizedValue: nil),
			"Handle inequality detects each single-field change")
		expect(h1.value == "+15555550100" && h1.normalizedValue == "+15555550100" && h1.type == .phoneNumber
			&& !h1.description.isEmpty, "Handle getters and description")
#if canImport(CallHistoryShims)
		let rawHandle = CHHandle()
		expect(Handle(chHandle: rawHandle, type: .generic, value: "x").chHandle === rawHandle,
			"Handle retains explicit chHandle")
#endif

		let callID = UUID()
		let now = Date(timeIntervalSince1970: 1700000000)
		let child = RecentCall(callStatus: .missed, serviceProvider: .telephony, mediaType: .audio)
		func makeCall(iso: String? = "us", isRead: Bool = true, id: UUID = callID) -> RecentCall {
			RecentCall(
				callStatus: .connectedOutgoing, coalescedCalls: [child], isoCountryCode: iso,
				serviceProvider: .faceTime, callerNetworkName: "TestNet", verificationStatus: .passed,
				emergencyMediaItems: [emVid], callerIDAvailability: .blocked, remoteParticipantHandles: [h1],
				date: now, isJunk: false, isRead: isRead, ttyType: .direct, uniqueID: id, mediaType: .video
			)
		}
		let call1 = makeCall()
		let call2 = makeCall()
		expect(call1 == call2 && Set([call1, call2]).count == 1, "RecentCall default-CHRecentCall Equatable/Hashable")
		expect(call1 != makeCall(iso: "ca") && call1 != makeCall(isRead: false) && call1 != makeCall(id: UUID()),
			"RecentCall inequality detects single-field changes")
		expect(call1.callStatus == .connectedOutgoing && call1.coalescedCalls.count == 1
			&& call1.isoCountryCode == "us" && call1.serviceProvider == .faceTime
			&& call1.callerNetworkName == "TestNet" && call1.verificationStatus == .passed
			&& call1.emergencyMediaItems.contains(emVid) && call1.callerIDAvailability == .blocked
			&& call1.remoteParticipantHandles.contains(h1) && call1.date == now && !call1.isJunk
			&& call1.isRead && call1.ttyType == .direct && call1.uniqueID == callID
			&& call1.mediaType == .video && !call1.description.isEmpty,
			"RecentCall getters return all fields and non-empty description")
#if canImport(CallHistoryShims)
		let rawCall = CHRecentCall()
		expect(RecentCall(chRecentCall: rawCall, uniqueID: callID).chRecentCall === rawCall,
			"RecentCall retains explicit chRecentCall")
#endif

		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		fflush(nil)
		exit(failures == 0 ? 0 : 1)
	}
}
