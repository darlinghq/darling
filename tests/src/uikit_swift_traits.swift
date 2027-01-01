// Copyright (C) 2026 Lubos Dolezel
//
// The force touch, legibility weight and toolbar item size traits in Swift. The expectations hold on macOS 26.7.3 (Mac
// Catalyst).

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

func names(_ traits: [UITrait]) -> [String] { return traits.map { "\($0)" }.sorted() }

MainActor.assumeIsolated {
    let none = UITraitCollection()
    check(none.forceTouchCapability == .unknown && none.legibilityWeight == .unspecified
        && none.toolbarItemPresentationSize == .unspecified, "defaults")
    let all = none.modifyingTraits {
        $0.forceTouchCapability = .available
        $0.legibilityWeight = .bold
        $0.toolbarItemPresentationSize = .small
    }
    check(all.forceTouchCapability == .available && all[UITraitLegibilityWeight.self] == .bold
        && all.toolbarItemPresentationSize == .small, "values")
    check(names(all.changedTraits(from: none))
        == ["UITraitForceTouchCapability", "UITraitLegibilityWeight", "UITraitToolbarItemPresentationSize"],
        "changed traits")
    let back = all.modifyingTraits { $0.legibilityWeight = .unspecified }
    check(back.legibilityWeight == .unspecified, "back to unspecified")
    check(names(back.changedTraits(from: all)) == ["UITraitLegibilityWeight"], "one changed trait")
    check(names(back.changedTraits(from: none)) == ["UITraitForceTouchCapability", "UITraitToolbarItemPresentationSize"], "others")
    let unspecified = UITraitCollection(legibilityWeight: .unspecified)
    check(unspecified == none && unspecified.changedTraits(from: none).isEmpty, "unspecified value")
    check(UITraitCollection(traitsFrom: [all, unspecified]).legibilityWeight == .bold, "merged unspecified value")

    // The same for traits that existed before.
    let dark = UITraitCollection(userInterfaceStyle: .dark)
    check(dark.modifyingTraits { $0.userInterfaceStyle = .unspecified } == none, "style back to unspecified")
    check(dark.replacing(UITraitUserInterfaceStyle.self, value: .light).userInterfaceStyle == .light, "replaced style")
    check(UITraitCollection(traitsFrom: [dark, UITraitCollection(userInterfaceStyle: .unspecified)]) == dark, "merged style")
    let large = UITraitCollection(preferredContentSizeCategory: .large)
    check(large.replacing(UITraitPreferredContentSizeCategory.self, value: .unspecified) == none, "size back to unspecified")

    func constants<T: UITraitDefinition>(_ trait: T.Type, _ name: String) {
        check(T.name == name && T.identifier == "UITrait" + name && !T.affectsColorAppearance, name)
    }
    constants(UITraitForceTouchCapability.self, "ForceTouchCapability")
    constants(UITraitLegibilityWeight.self, "LegibilityWeight")
    constants(UITraitToolbarItemPresentationSize.self, "ToolbarItemPresentationSize")

    // Each trait can be set, and is unspecified again after its default is set.
    func resets<T: UITraitDefinition>(_ trait: T.Type, _ value: T.Value, _ line: Int = #line)
        where T.Value: RawRepresentable, T.Value.RawValue == Int {
        let changed = none.replacing(trait, value: value)
        check(names(changed.changedTraits(from: none)) == ["\(trait)"], "\(trait) set", line)
        check(changed.replacing(trait, value: T.defaultValue) == none, "\(trait) reset", line)
    }
    resets(UITraitForceTouchCapability.self, .available)
    resets(UITraitLegibilityWeight.self, .bold)
    resets(UITraitToolbarItemPresentationSize.self, .small)
    resets(UITraitUserInterfaceIdiom.self, .pad)
    resets(UITraitHorizontalSizeClass.self, .compact)
    resets(UITraitVerticalSizeClass.self, .compact)
    resets(UITraitDisplayGamut.self, .P3)
    resets(UITraitAccessibilityContrast.self, .high)
    resets(UITraitUserInterfaceLevel.self, .elevated)
    resets(UITraitActiveAppearance.self, .active)
    resets(UITraitLayoutDirection.self, .rightToLeft)
    let scaled = none.replacing(UITraitDisplayScale.self, value: 2)
    check(names(scaled.changedTraits(from: none)) == ["UITraitDisplayScale"], "scale set")
    check(scaled.replacing(UITraitDisplayScale.self, value: 0) == none, "scale reset")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
