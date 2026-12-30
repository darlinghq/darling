// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

/// An effect instance attached to a `VFXScene`.
open class VFXEffect {
    open internal(set) weak var scene: VFXScene?

    public init() {}
}

/// A scene holding an ordered list of attached `VFXEffect` instances.
open class VFXScene {
    open private(set) var effects: [VFXEffect] = []

    public init(effects: [VFXEffect] = []) {
        for effect in effects {
            addEffect(effect)
        }
    }

    open func addEffect(_ effect: VFXEffect) {
        if let previous = effect.scene, previous !== self {
            previous.removeEffect(effect)
        }
        if !effects.contains(where: { $0 === effect }) {
            effects.append(effect)
        }
        effect.scene = self
    }

    open func removeEffect(_ effect: VFXEffect) {
        effects.removeAll { $0 === effect }
        if effect.scene === self {
            effect.scene = nil
        }
    }

    open func removeAllEffects() {
        let current = effects
        effects.removeAll()
        for effect in current where effect.scene === self {
            effect.scene = nil
        }
    }
}
