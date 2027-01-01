// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The names that Magnifier imports from MagnifierSupport exist, its delegate can be made and its scene too.

import AppKit
import Combine
import Darwin
import MagnifierSupport
import SwiftUI

@main
struct Test {
    @MainActor static var failures = 0

    @MainActor static func expect(_ ok: Bool, _ what: String) {
        print(ok ? "ok:" : "FAIL:", what)
        failures += ok ? 0 : 1
    }

    @MainActor static func main() {
        let names = [
            "$s16MagnifierSupport13MyAppDelegateCMn",
            "$s16MagnifierSupport13MyAppDelegateCMa",
            "$s16MagnifierSupport13MyAppDelegateC7Combine16ObservableObjectAAMc",
            "$s16MagnifierSupport15CompositionRootO9mainSceneQrvgZ",
            "$s16MagnifierSupport15CompositionRootO9mainSceneQrvpZQOMQ",
            "OBJC_CLASS_$_MagnifierObjc",
        ]
        let anywhere = UnsafeMutableRawPointer(bitPattern: -2) // RTLD_DEFAULT
        for name in names {
            expect(dlsym(anywhere, name) != nil, name)
        }

        let delegate: NSObject = MyAppDelegate()
        expect(delegate is any ObservableObject, "the delegate is an ObservableObject")
        expect((delegate as? NSApplicationDelegate)?.applicationShouldTerminateAfterLastWindowClosed?(.shared) == true,
               "the delegate quits with the last window")

        let scene = CompositionRoot.mainScene
        expect(String(describing: type(of: scene)).hasPrefix("Window<"), "the scene is a window")

        exit(failures == 0 ? 0 : 1)
    }
}
