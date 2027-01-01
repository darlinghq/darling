// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import AppKit
import Combine

// ObservableObject: the application keeps the delegate with NSApplicationDelegateAdaptor and imports this conformance.
public final class MyAppDelegate: NSObject, NSApplicationDelegate, ObservableObject {
    // GUESS: a viewer with one window has nothing left to do without it.
    public func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        true
    }
}
