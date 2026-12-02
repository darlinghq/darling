// Copyright (C) 2026 Lubos Dolezel
//
// WidgetCenter on a machine without widgets: the shared center is one object, the reload requests and invalidations
// return, and the list of configured widgets is empty for an application bundle and a ChronoCoreErrorDomain error
// (code 27) for a command line tool, called back from a thread other than the caller's. Run it as a plain tool and
// copied into an .app (Contents/MacOS/<name>, with an Info.plist that has a CFBundleIdentifier); the expectation
// follows Bundle.main. Only API that the macOS SDK declares is used, so this file also builds and passes against
// the real WidgetKit on a Mac whose user has no widgets (macOS 26.7.3 observation).
// Build on a Mac: swiftc -o widgetkit_stub widgetkit_stub.swift

import Darwin
import Dispatch
import Foundation
import WidgetKit

private func fail(_ message: String) -> Never {
    fputs("FAIL: \(message)\n", stderr)
    exit(1)
}

let isApp = Bundle.main.bundleURL.pathExtension == "app"

let center = WidgetCenter.shared
if WidgetCenter.shared !== center { fail("WidgetCenter.shared is not one object") }

// the calls an application makes when its data changes
center.reloadAllTimelines()
center.reloadTimelines(ofKind: "com.example.widget")
center.reloadTimelines(ofKind: "")
center.invalidateConfigurationRecommendations()
center.invalidateRelevance(ofKind: "com.example.widget")

// the completion comes from another thread than the caller's
let done = DispatchSemaphore(value: 0)
nonisolated(unsafe) var configurations: [WidgetInfo]?
nonisolated(unsafe) var failure: Error?
nonisolated(unsafe) var sameThread = true
let caller = Thread.current
center.getCurrentConfigurations { result in
    sameThread = Thread.current == caller
    switch result {
    case .success(let infos): configurations = infos
    case .failure(let error): failure = error
    }
    done.signal()
}
if done.wait(timeout: .now() + 10) == .timedOut { fail("getCurrentConfigurations never called back") }
if sameThread { fail("getCurrentConfigurations called back on the calling thread") }
if isApp {
    if let failure { fail("getCurrentConfigurations failed in an app bundle: \(failure)") }
    guard let configurations else { fail("getCurrentConfigurations gave no list") }
    if !configurations.isEmpty { fail("expected no configured widgets, got \(configurations.count)") }
} else {
    guard let failure else { fail("getCurrentConfigurations succeeded in a tool") }
    let error = failure as NSError
    if error.domain != "ChronoCoreErrorDomain" || error.code != 27 { fail("unexpected error \(error)") }
}

// the async forms agree with the callback form
let asyncDone = DispatchSemaphore(value: 0)
nonisolated(unsafe) var asyncOutcome = ""
nonisolated(unsafe) var pushInfoIsNil = false
Task {
    do {
        let infos = try await center.currentConfigurations()
        asyncOutcome = "success \(infos.count)"
    } catch {
        let nsError = error as NSError
        asyncOutcome = "failure \(nsError.domain) \(nsError.code)"
    }
    pushInfoIsNil = await center.currentPushInfo == nil
    asyncDone.signal()
}
if asyncDone.wait(timeout: .now() + 10) == .timedOut { fail("the async calls never returned") }
let expectedAsync = isApp ? "success 0" : "failure ChronoCoreErrorDomain 27"
if asyncOutcome != expectedAsync { fail("currentConfigurations() gave \(asyncOutcome), expected \(expectedAsync)") }
if !pushInfoIsNil { fail("currentPushInfo is not nil without widgets") }

// the user-info keys of the notifications a widget reload carries
if WidgetCenter.UserInfoKey.kind != "WGWidgetUserInfoKeyKind" { fail("UserInfoKey.kind") }
if WidgetCenter.UserInfoKey.family != "WGWidgetUserInfoKeyFamily" { fail("UserInfoKey.family") }
if WidgetCenter.UserInfoKey.activityID != "WGWidgetUserInfoKeyActivityID" { fail("UserInfoKey.activityID") }

// the widget families macOS knows: raw values 0 through 4, nothing else
let names = ["systemSmall", "systemMedium", "systemLarge", "systemExtraLarge", "systemExtraLargePortrait"]
for (raw, name) in names.enumerated() {
    guard let family = WidgetFamily(rawValue: raw) else { fail("no widget family with raw value \(raw)") }
    if family.rawValue != raw { fail("raw value of \(name)") }
    if "\(family)" != name || family.description != name || family.debugDescription != name {
        fail("description of \(name) is \(family)")
    }
}
for raw in [-1, 5, 6, 7, 8, 19] {
    if WidgetFamily(rawValue: raw) != nil { fail("widget family with raw value \(raw)") }
}
if Set([WidgetFamily.systemSmall, .systemMedium, .systemLarge, .systemSmall]).count != 3 {
    fail("widget families are not distinct and hashable")
}

print("PASS")
