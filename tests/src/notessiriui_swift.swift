// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import NotesSiriUI

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition {
        print("FAIL:", label)
        failures += 1
    }
}

@main
struct NotesSiriUISwiftTest {
    static func main() async throws {
        let view = NotesSiriListView(noteIdentifier: "note", headerText: nil)
        check(view != nil, "a list view can be built without a header")
        print(failures == 0 ? "PASS: notessiriui_swift" : "FAIL: notessiriui_swift (\(failures))")
        exit(failures == 0 ? 0 : 1)
    }
}
