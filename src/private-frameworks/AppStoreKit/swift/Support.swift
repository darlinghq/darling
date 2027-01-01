// Copyright (C) 2026 Lubos Dolezel
//
// What the generated declarations need: the end of every body that is not written yet, the log of the stubs, and two
// types that the generated code names. Hand-written; not an AppStoreKit API.
import Foundation
import CoreGraphics
import JetEngine
import JetUI
import JetUIShims

@inline(never) func notWritten(_ name: Swift.StaticString) -> Swift.Never {
    NSLog("%@", "AppStoreKit: \(name) is not implemented in Darling; the program stops here.")
    abort()
}

func notWrittenValue<T>(_ name: Swift.StaticString) -> T { notWritten(name) }

private let loggedStubs = NSMutableSet()

/// Says once for each name that a call did nothing.
func logStub(_ name: Swift.StaticString) {
    objc_sync_enter(loggedStubs)
    defer { objc_sync_exit(loggedStubs) }
    let text = "\(name)"
    if !loggedStubs.contains(text) {
        loggedStubs.add(text)
        NSLog("%@", "AppStoreKit: \(text) is a stub in Darling and does nothing.")
    }
}

public struct NotWrittenAction: JetEngine.ActionModel {}

internal struct _ASKClosureDimension: JetUI.AnyDimension {
    let fn: (any JetUI.JetTraitEnvironment) -> CoreGraphics.CGFloat
    func rawValue(in traitEnvironment: any JetUI.JetTraitEnvironment) -> CoreGraphics.CGFloat {
        fn(traitEnvironment)
    }
}

struct NotWrittenLayout: JetUI.PrimitiveLayout {
    struct Placements: JetUI.PlacementSequence {
        var measure: JUMeasurements { notWritten("NotWrittenLayout.measure") }
    }
    func layout(relativeTo rect: CGRect, with traitCollection: JUTraitCollection) -> Placements { notWritten("NotWrittenLayout.layout") }
}
