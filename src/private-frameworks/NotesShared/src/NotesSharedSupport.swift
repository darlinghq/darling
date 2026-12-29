// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

private let reportedLock = NSLock()
private var reported = Set<String>()

func unimplemented(_ name: String) {
    reportedLock.lock()
    defer { reportedLock.unlock() }
    if reported.insert(name).inserted {
        NSLog("NotesShared: %@ is not implemented", name)
    }
}

struct UnimplementedError: Error {
    let name: String

    init(_ name: String) {
        unimplemented(name)
        self.name = name
    }
}
