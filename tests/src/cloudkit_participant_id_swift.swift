// Copyright (C) 2026 Darling developers
//
// The Swift form of CKShareParticipant.participantID gives the value of the Objective-C property.
// Build on macOS with swiftc cloudkit_participant_id_swift.swift and run the binary in Darling. Passes on macOS 26.

import CloudKit
import Foundation

let share = CKShare(recordZoneID: CKRecordZone.ID(zoneName: "zone", ownerName: CKCurrentUserDefaultName))
let expected = share.owner.value(forKey: "participantID") as? String
let passed = expected != nil && share.owner.participantID == expected
print(passed ? "PASS" : "FAIL")
exit(passed ? 0 : 1)
