// Copyright (C) 2026 Darling Developers
//
// Tests DeclaredAgeRange.framework exports and AgeRangeService validation/error semantics.
// Runs on Darling.

import AppKit
import Darwin
import DeclaredAgeRange
import Foundation
import ObjectiveC

@main
struct DeclaredAgeRangeTest {
    static func main() async {
        setbuf(stdout, nil)
        var failures = 0
        func check(_ condition: Bool, _ what: String) {
            print(condition ? "PASS" : "FAIL", what)
            if !condition { failures += 1 }
        }

        let symbols = [
            "$s16DeclaredAgeRange0bC7ServiceV07requestbC08ageGates__2inAC8ResponseOSi_SiSgAISo8NSWindowCtYaKF",
            "$s16DeclaredAgeRange0bC7ServiceV07requestbC08ageGates__2inAC8ResponseOSi_SiSgAISo8NSWindowCtYaKFTu",
            "$s16DeclaredAgeRange0bC7ServiceV0bC0V10lowerBoundSiSgvg",
            "$s16DeclaredAgeRange0bC7ServiceV0bC0VMa",
            "$s16DeclaredAgeRange0bC7ServiceV5ErrorOMa",
            "$s16DeclaredAgeRange0bC7ServiceV5ErrorO12notAvailableyA2EmFWC",
            "$s16DeclaredAgeRange0bC7ServiceV5ErrorO14invalidRequestyA2EmFWC",
            "$s16DeclaredAgeRange0bC7ServiceV6sharedACvgZ",
            "$s16DeclaredAgeRange0bC7ServiceV8ResponseOMa",
            "$s16DeclaredAgeRange0bC7ServiceV8ResponseO15declinedSharingyA2EmFWC",
            "$s16DeclaredAgeRange0bC7ServiceV8ResponseO7sharingyAeC0bC0V_tcAEmFWC",
            "$s16DeclaredAgeRange0bC7ServiceVMa",
        ]
        for sym in symbols {
            check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
        }

        // 1. Value types, pattern matching, and LocalizedError conformance
        let range = AgeRangeService.AgeRange(lowerBound: 13, upperBound: 17)
        check(range.lowerBound == 13 && range.upperBound == 17, "AgeRange stores lowerBound and upperBound")
        let sharing = AgeRangeService.Response.sharing(range: range)
        let declined = AgeRangeService.Response.declinedSharing
        check(sharing != declined, "Response cases distinguish .sharing and .declinedSharing")
        if case .sharing(range: let extracted) = sharing {
            check(extracted.lowerBound == 13 && extracted.upperBound == 17, "Response.sharing payload matches")
        } else {
            check(false, "Response.sharing failed pattern match")
        }
        check(!(AgeRangeService.Error.invalidRequest.errorDescription ?? "").isEmpty, "invalidRequest provides errorDescription")
        check(!(AgeRangeService.Error.notAvailable.errorDescription ?? "").isEmpty, "notAvailable provides errorDescription")

        // 2. requestAgeRange validation and .notAvailable behavior (no display required)
        guard let dummyWindow = class_createInstance(NSWindow.self, 0) as? NSWindow else {
            check(false, "failed to allocate NSWindow placeholder")
            exit(1)
        }
        let service = AgeRangeService.shared

        func expectError(
            _ expected: AgeRangeService.Error,
            _ label: String,
            t1: Int,
            t2: Int? = nil,
            t3: Int? = nil
        ) async {
            do {
                _ = try await service.requestAgeRange(ageGates: t1, t2, t3, in: dummyWindow)
                check(false, "\(label) unexpectedly succeeded")
            } catch let err as AgeRangeService.Error {
                check(err == expected, "\(label) threw \(expected)")
            } catch {
                check(false, "\(label) threw unexpected error \(error)")
            }
        }

        await expectError(.invalidRequest, "threshold1 == 0", t1: 0)
        await expectError(.invalidRequest, "threshold1 < 0", t1: -5)
        await expectError(.invalidRequest, "equal thresholds (13, 13)", t1: 13, t2: 13)
        await expectError(.invalidRequest, "adjacent span < 2 (13, 14)", t1: 13, t2: 14)
        await expectError(.invalidRequest, "descending thresholds (18, 13)", t1: 18, t2: 13)
        await expectError(.invalidRequest, "overflow guard (1, Int.min)", t1: 1, t2: Int.min)
        await expectError(.invalidRequest, "overflow guard (Int.max, Int.max)", t1: Int.max, t2: Int.max)
        await expectError(.invalidRequest, "overflow guard (1, 3, Int.min)", t1: 1, t2: 3, t3: Int.min)
        await expectError(.invalidRequest, "overflow guard (1, Int.max - 1, Int.max)", t1: 1, t2: Int.max - 1, t3: Int.max)
        await expectError(.invalidRequest, "nil t2 with non-nil t3 (13, nil, 18)", t1: 13, t2: nil, t3: 18)
        await expectError(.invalidRequest, "third threshold span < 2 (13, 16, 17)", t1: 13, t2: 16, t3: 17)
        await expectError(.notAvailable, "valid single gate (13)", t1: 13)
        await expectError(.notAvailable, "valid two gates (13, 18)", t1: 13, t2: 18)
        await expectError(.notAvailable, "valid three gates (13, 16, 18)", t1: 13, t2: 16, t3: 18)

        print(failures == 0 ? "PASS all" : "FAIL \(failures)")
        withExtendedLifetime(dummyWindow) {
            exit(failures == 0 ? 0 : 1)
        }
    }
}
