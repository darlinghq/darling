// Copyright (C) 2026 Lubos Dolezel
//
// WidgetCenter on a machine without widgets: the shared center is one object, the reload requests return, and the
// list of configured widgets is empty. Only API that the macOS SDK declares is used, so this file also builds and
// passes against the real WidgetKit on a Mac whose user has no widgets on the desktop or in the notification center.
// Build (arm64): swiftc -frontend -c with the Darling Swift overlay modules, then link WidgetKit.framework.

import Darwin
import Dispatch
import Foundation
import WidgetKit

private func fail(_ message: String) -> Never {
    fputs("FAIL: \(message)\n", stderr)
    exit(1)
}

let center = WidgetCenter.shared
if WidgetCenter.shared !== center { fail("WidgetCenter.shared is not one object") }

// the calls an application makes when its data changes
center.reloadAllTimelines()
center.reloadTimelines(ofKind: "com.example.widget")
center.reloadTimelines(ofKind: "")
center.invalidateConfigurationRecommendations()

let done = DispatchSemaphore(value: 0)
nonisolated(unsafe) var configurations: [WidgetInfo]?
nonisolated(unsafe) var failure: Error?
center.getCurrentConfigurations { result in
    switch result {
    case .success(let infos): configurations = infos
    case .failure(let error): failure = error
    }
    done.signal()
}
if done.wait(timeout: .now() + 10) == .timedOut { fail("getCurrentConfigurations never called back") }
if let failure { fail("getCurrentConfigurations failed: \(failure)") }
guard let configurations else { fail("getCurrentConfigurations gave no list") }
if !configurations.isEmpty { fail("expected no configured widgets, got \(configurations.count)") }

// the widget families the SDK declares for macOS
let families: [WidgetFamily] = [.systemSmall, .systemMedium, .systemLarge]
if Set(families).count != 3 { fail("widget families are not distinct") }

print("PASS")
