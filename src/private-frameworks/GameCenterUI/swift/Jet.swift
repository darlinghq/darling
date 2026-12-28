// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUI
import JetUIShims

extension FlankedHorizontalLayout: Measurable {
    // The children are private to JetUI, so measuring places them; the next placement puts them back.
    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        let placed = placeChildren(relativeTo: CGRect(origin: .zero, size: size), in: traitEnvironment)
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
