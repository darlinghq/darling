// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

private let logLock = NSLock()
private var logged = Set<String>()

func notImplemented(_ name: String) {
    logLock.lock()
    defer { logLock.unlock() }
    if logged.insert(name).inserted {
        NSLog("NotesUI: %@ is not implemented", name)
    }
}

func unsupported(_ name: String) -> Error {
    notImplemented(name)
    return CocoaError(.featureUnsupported)
}
