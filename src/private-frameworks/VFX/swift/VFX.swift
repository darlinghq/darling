// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

/// An effect instance attached to a `VFXScene`.
open class VFXEffect {
    open internal(set) weak var scene: VFXScene?

    public init() {}
}

/// A scene holding `VFXEffect` instances.
// GUESS: nothing that attaches an effect is among the imported names, so a scene has no effects and an effect no scene.
open class VFXScene {
    open private(set) var effects: [VFXEffect] = []

    public init() {}
}
