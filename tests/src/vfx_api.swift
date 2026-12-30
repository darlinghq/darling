// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import VFX

var passed = 0
var failed = 0

func check(_ cond: Bool, _ msg: String) {
    if cond {
        passed += 1
    } else {
        failed += 1
        print("FAIL: \(msg)")
    }
}

private final class CustomEffect: VFXEffect {
    let label: String
    init(label: String) {
        self.label = label
        super.init()
    }
}

private final class CustomScene: VFXScene {
    var didAddCount = 0
    override func addEffect(_ effect: VFXEffect) {
        didAddCount += 1
        super.addEffect(effect)
    }
}

@main
struct VFXAPITest {
    static func main() {
        // Basic empty scene and unattached effect
        let sceneA = VFXScene()
        let e1 = VFXEffect()
        check(sceneA.effects.isEmpty, "new scene has empty effects")
        check(e1.scene == nil, "new effect has nil scene")

        // Attach & deduplicate
        sceneA.addEffect(e1)
        sceneA.addEffect(e1)
        check(sceneA.effects.count == 1, "addEffect deduplicates identical effect")
        check(sceneA.effects.first === e1, "effects contains added effect")
        check(e1.scene === sceneA, "effect.scene points to owning scene")

        // Init with multiple effects + duplicates
        let e2 = VFXEffect()
        let e3 = VFXEffect()
        let sceneB = VFXScene(effects: [e2, e3, e2])
        check(sceneB.effects.count == 2, "init(effects:) deduplicates")
        check(e2.scene === sceneB && e3.scene === sceneB, "init(effects:) sets back-references")

        // Reparenting effect from sceneB to sceneA detaches from sceneB
        sceneA.addEffect(e2)
        check(sceneA.effects.count == 2, "sceneA gained e2")
        check(sceneB.effects.count == 1 && sceneB.effects.first === e3, "sceneB detached e2")
        check(e2.scene === sceneA, "e2.scene updated to sceneA")

        // Remove individual effect (and removing absent effect is safe)
        sceneA.removeEffect(e3)
        check(sceneA.effects.count == 2 && e3.scene === sceneB, "removing absent effect does not disturb other scene")
        sceneA.removeEffect(e1)
        check(sceneA.effects.count == 1 && sceneA.effects.first === e2, "removeEffect removes e1")
        check(e1.scene == nil, "removed effect has nil scene")

        // Remove all effects
        sceneA.removeAllEffects()
        check(sceneA.effects.isEmpty, "removeAllEffects clears sceneA")
        check(e2.scene == nil, "removeAllEffects clears e2.scene")

        // Weak back-reference zeroes when scene deallocates (no retain cycle)
        let weakCheckEffect = VFXEffect()
        do {
            let tempScene = VFXScene(effects: [weakCheckEffect])
            check(weakCheckEffect.scene === tempScene, "tempScene owns weakCheckEffect")
        }
        check(weakCheckEffect.scene == nil, "effect.scene is nil after owning scene deallocates")

        // Subclassing open classes works
        let customScene = CustomScene()
        let customEffect = CustomEffect(label: "spark")
        customScene.addEffect(customEffect)
        check(customScene.didAddCount == 1, "open override addEffect called")
        check((customScene.effects.first as? CustomEffect)?.label == "spark", "subclass preserved in effects")
        check(customEffect.scene === customScene, "subclass back-reference set")

        // Direct dlsym verification of all 3 target symbols on loaded VFX image
        let targetSymbols = [
            "$s3VFX8VFXSceneC7effectsSayAA9VFXEffectCGvgTj",
            "$s3VFX9VFXEffectC5sceneAA8VFXSceneCSgvgTj",
            "$s3VFX9VFXEffectCMa",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), targetSymbols[0])
        var vfxHandle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            check(path.hasSuffix("/VFX.framework/Versions/A/VFX") || path.hasSuffix("/VFX"),
                  "resolved image is VFX (\(path))")
            vfxHandle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY)
        }
        check(vfxHandle != nil, "VFX framework image loaded")
        if let handle = vfxHandle {
            defer { dlclose(handle) }
            for sym in targetSymbols {
                check(dlsym(handle, sym) != nil, "symbol present: \(sym)")
            }
        }

        if failed == 0 {
            print("PASS: vfx_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: vfx_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
