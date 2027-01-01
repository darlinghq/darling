// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUI
import JetUIShims

// The view objects that a layout holds, however deep.
private func heldViews(_ value: Any, _ seen: inout Set<ObjectIdentifier>) -> [any LayoutView] {
    if type(of: value) is AnyClass {
        let object = value as AnyObject
        guard seen.insert(ObjectIdentifier(object)).inserted else { return [] }
        if let view = object as? any LayoutView { return [view] }
    }
    var views: [any LayoutView] = []
    var mirror: Mirror? = Mirror(reflecting: value)
    while let current = mirror {
        for child in current.children { views += heldViews(child.value, &seen) }
        mirror = current.superclassMirror
    }
    return views
}

extension FlankedHorizontalLayout: Measurable {
    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        // JetUI keeps the parts private and a Layout can only be placed, so every frame is put back.
        var seen = Set<ObjectIdentifier>()
        let saved = heldViews(self, &seen).map { ($0, $0.frame) }
        let placed = placeChildren(relativeTo: CGRect(origin: .zero, size: size), in: traitEnvironment)
        for (held, frame) in saved {
            var view = held
            view.frame = frame
        }
        return JUMeasurements(size: placed.size, firstBaseline: placed.baselines.first,
                              lastBaseline: placed.baselines.last)
    }
}

extension NSFont {
    public static func preferredFont(forUseWith useCase: FontUseCase,
                                     in traitEnvironment: any JetTraitEnvironment) -> NSFont {
        preferredFont(forUseWith: useCase, compatibleWith: traitEnvironment.traitCollection)
    }
}
