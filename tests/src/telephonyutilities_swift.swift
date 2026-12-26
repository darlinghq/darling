// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The description of a recorded call that TelephonyUtilities decodes, and composing a recording from nothing.
// Prints PASS when everything holds; the exit code is the number of failed checks.

import Foundation
import TelephonyUtilities

@main
struct TelephonyUtilitiesTest {
    static let complete: [String: Any] = [
        "locale": "en_US", "startTimeStamp": 1234.5, "localHandle": "+15550100", "remoteHandle": "",
    ]

    static func decode(_ object: [String: Any]) throws -> RecordingMetadata {
        try JSONDecoder().decode(RecordingMetadata.self, from: JSONSerialization.data(withJSONObject: object))
    }

    static func main() async {
        var failures: Int32 = 0
        func check(_ condition: Bool, _ what: String) {
            if !condition {
                print("FAIL \(what)")
                failures += 1
            }
        }

        let metadata = try? decode(complete.merging(["other": 1]) { old, _ in old })
        check(metadata?.localHandle == "+15550100", "localHandle")
        check(metadata?.remoteHandle == "", "remoteHandle")
        check(metadata?.startTimeStamp == Date(timeIntervalSinceReferenceDate: 1234.5), "startTimeStamp")

        for key in complete.keys.sorted() {
            var object = complete
            object[key] = nil
            do {
                _ = try decode(object)
                check(false, "\(key) is required")
            } catch DecodingError.keyNotFound(let missing, _) {
                check(missing.stringValue == key, "\(key) is the missing key")
            } catch {
                check(false, "\(key) missing: \(error)")
            }
            object[key] = NSNull()
            do {
                _ = try decode(object)
                check(false, "\(key) is not null")
            } catch DecodingError.valueNotFound(_, let context) {
                check(context.codingPath.map(\.stringValue) == [key], "\(key) is the null key")
            } catch {
                check(false, "\(key) null: \(error)")
            }
        }

        let directory = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        do {
            try await RecordingMediaComposer.composeRecording(from: directory)
            check(!FileManager.default.fileExists(atPath: directory.path), "nothing is created at a missing path")
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
            try await RecordingMediaComposer.composeRecording(from: directory)
            check(try FileManager.default.contentsOfDirectory(atPath: directory.path).isEmpty, "an empty directory stays empty")
            let file = directory.appendingPathComponent("file.m4a")
            try Data("no audio".utf8).write(to: file)
            try await RecordingMediaComposer.composeRecording(from: file)
            try await RecordingMediaComposer.composeRecording(from: directory)
            check(try FileManager.default.contentsOfDirectory(atPath: directory.path).count == 1, "no file is added")
            check(try Data(contentsOf: file) == Data("no audio".utf8), "the file is not changed")
            try FileManager.default.removeItem(at: directory)
        } catch {
            check(false, "nothing to compose: \(error)")
        }

        check(NSClassFromString("TUCallCenter") != nil, "TUCallCenter")

        if failures == 0 {
            print("PASS")
        }
        exit(failures)
    }
}
