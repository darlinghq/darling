//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Tests AppIntents.AppEntityVisualState and _AppIntents_AppKit annotations and symbol image initializer.

import AppIntents
import AppKit
import Darwin
import Foundation
import _AppIntents_AppKit

setbuf(stdout, nil)

struct SampleEntity: AppEntity {
    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Sample" }
    static var defaultQuery: SampleQuery { SampleQuery() }
    var id: String
    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "Sample") }
}

struct SampleQuery: EntityQuery {
    func entities(for identifiers: [String]) async throws -> [SampleEntity] { [] }
}

MainActor.assumeIsolated {
    var failures = 0
    func check(_ condition: Bool, _ what: String) {
        print(condition ? "PASS" : "FAIL", what)
        if !condition { failures += 1 }
    }

    let symbols = [
        "$s10AppIntents0A17EntityVisualStateV10isSelected0F11Highlighted0F7Focused0F8Disabled0F7Editing0F7PrimaryACSb_S5btcfC",
        "$s10AppIntents0A17EntityVisualStateVMa",
        "$s10AppIntents0A17EntityVisualStateVMn",
        "$s10AppIntents0A17EntityVisualStateVs10SetAlgebraAAMc",
        "$s012_AppIntents_A3Kit0A20EntityViewAnnotationC6entity5stateACx_0aB00aD11VisualStateVtcAF0aD0Rzlufc",
        "$s012_AppIntents_A3Kit0A20EntityViewAnnotationCMa",
        "$sSo6NSViewC012_AppIntents_B3KitE8annotate4withyAC0B20EntityViewAnnotationC_tF",
        "$sSo6NSViewC012_AppIntents_B3KitE06updateB16EntityAnnotation4withy0bC00bF11VisualStateV_tF",
        "$s10AppIntents21DisplayRepresentationV5ImageV01_ab1_A3KitE10systemName9tintColor19symbolConfigurationAESgSS_So7NSColorCSgSo013NSImageSymbolL0CSgtcfC",
    ]
    for sym in symbols {
        check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
    }

    // 1. AppEntityVisualState flags and SetAlgebra operations
    let empty: AppEntityVisualState = []
    check(empty.isEmpty, "empty visual state is empty")
    let flags = AppEntityVisualState(isSelected: true, isHighlighted: false, isFocused: true, isDisabled: false, isEditing: true, isPrimary: false)
    check(flags.contains(.selected) && flags.contains(.focused) && flags.contains(.editing), "flag init sets requested bits")
    check(!flags.contains(.highlighted) && !flags.contains(.disabled) && !flags.contains(.primary), "flag init clears unset bits")
    let unioned = flags.union(.primary)
    check(unioned.contains(.primary) && unioned.intersection(.selected) == .selected, "SetAlgebra union and intersection work")
    let states: [AppEntityVisualState] = [.selected, .highlighted, .focused, .disabled, .editing, .primary]
    let single = [AppEntityVisualState(isSelected: true), AppEntityVisualState(isHighlighted: true),
        AppEntityVisualState(isFocused: true), AppEntityVisualState(isDisabled: true),
        AppEntityVisualState(isEditing: true), AppEntityVisualState(isPrimary: true)]
    check(single == states, "each single-flag init equals its static member")
    check(states.allSatisfy { !$0.isEmpty }, "no state is empty")
    check(states.indices.allSatisfy { a in states.indices.allSatisfy { a == $0 || states[a].isDisjoint(with: states[$0]) } },
        "the states are pairwise disjoint")

    // 2. AppEntityViewAnnotation + NSView.annotate(with:) + NSView.updateAppEntityAnnotation(with:)
    let entity = SampleEntity(id: "sample-1")
    let annotation = AppEntityViewAnnotation(entity: entity, state: flags)
    check(annotation.entityIdentifier == EntityIdentifier(for: entity), "annotation keeps entityIdentifier")
    check(annotation.state == flags, "annotation keeps initial state")

    let view = NSView()
    view.updateAppEntityAnnotation(with: .highlighted)
    check(view.appEntityIdentifier == nil, "updating unannotated view is a safe no-op")
    view.annotate(with: annotation)
    check(view.appEntityIdentifier == EntityIdentifier(for: entity), "annotate(with:) sets appEntityIdentifier")
    let updated = AppEntityVisualState(isDisabled: true, isPrimary: true)
    view.updateAppEntityAnnotation(with: updated)
    check(annotation.state == updated, "updateAppEntityAnnotation(with:) updates attached annotation state")

    let defaultAnnotation = AppEntityViewAnnotation(entity: entity)
    check(defaultAnnotation.state.isEmpty, "annotation defaults to empty state")

    weak var weakAnnotation: AppEntityViewAnnotation?
    autoreleasepool {
        let ephemeralView = NSView()
        let ephemeral = AppEntityViewAnnotation(entity: entity, state: .selected)
        weakAnnotation = ephemeral
        ephemeralView.annotate(with: ephemeral)
    }
    check(weakAnnotation == nil, "releasing NSView releases attached annotation")

    // 3. DisplayRepresentation.Image(systemName:tintColor:symbolConfiguration:)
    let plain = DisplayRepresentation.Image(systemName: "star", tintColor: nil, symbolConfiguration: nil)
    check(plain != nil && plain == DisplayRepresentation.Image(systemName: "star"), "plain tinted init equals systemName init")
    let red = DisplayRepresentation.Image(systemName: "star", tintColor: .red, symbolConfiguration: nil)
    let blue = DisplayRepresentation.Image(systemName: "star", tintColor: .blue, symbolConfiguration: nil)
    check(red != nil && blue != nil && red != plain && red != blue, "distinct tint colors produce distinct images")
    let cfgSmall = NSImageSymbolConfiguration(pointSize: 14, weight: .regular)
    let cfgLarge = NSImageSymbolConfiguration(pointSize: 20, weight: .bold)
    let configuredSmall = DisplayRepresentation.Image(systemName: "star", tintColor: .red, symbolConfiguration: cfgSmall)
    let configuredLarge = DisplayRepresentation.Image(systemName: "star", tintColor: .red, symbolConfiguration: cfgLarge)
    check(configuredSmall != nil && configuredLarge != nil && configuredSmall != red && configuredSmall != configuredLarge, "distinct symbol configurations produce distinct images")
    let same = DisplayRepresentation.Image(systemName: "star", tintColor: .red, symbolConfiguration: cfgSmall)
    check(same == configuredSmall, "identical tinted configured images are equal")
    let encoded = try? JSONEncoder().encode(configuredSmall)
    let decoded = encoded.flatMap { try? JSONDecoder().decode(DisplayRepresentation.Image.self, from: $0) }
    check(decoded != nil && decoded == configuredSmall, "Codable round-trip preserves tinted configured image")

    print(failures == 0 ? "PASS all" : "FAIL \(failures)")
    exit(failures == 0 ? 0 : 1)
}
