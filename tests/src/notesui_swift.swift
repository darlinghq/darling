// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Foundation
import NotesUI

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition {
        print("FAIL:", label)
        failures += 1
    }
}

@main
struct NotesUISwiftTest {
    static func main() async throws {
        let text = NSAttributedString(string: "a@b@")
        let changed = text.withMutations { $0.replace(placeholder: "@", with: NSImage(size: NSSize(width: 1, height: 1))) }
        check(text.string == "a@b@", "withMutations leaves the original")
        check(changed.string == "a\u{FFFC}b\u{FFFC}", "every placeholder becomes an attachment")
        print(failures == 0 ? "PASS: notesui_swift" : "FAIL: notesui_swift (\(failures))")
        exit(failures == 0 ? 0 : 1)
    }
}
