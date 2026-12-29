// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Foundation
import NotesEditor

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition {
        print("FAIL:", label)
        failures += 1
    }
}

@main
struct NotesEditorSwiftTest {
    static func main() async throws {
        let image = await CollaboratorStatusView.fetchAvatarImage(for: nil, size: CGSize(width: 32, height: 32))
        check(image == nil, "no avatar without a participant")
        print(failures == 0 ? "PASS: noteseditor_swift" : "FAIL: noteseditor_swift (\(failures))")
        exit(failures == 0 ? 0 : 1)
    }
}
