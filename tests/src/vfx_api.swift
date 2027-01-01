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
    let own = [VFXEffect()]
    override var effects: [VFXEffect] { own }
}

@main
struct VFXAPITest {
    static func main() {
        // Empty scene and unattached effect
        let sceneA = VFXScene()
        let e1 = VFXEffect()
        check(sceneA.effects.isEmpty, "new scene has empty effects")
        check(e1.scene == nil, "new effect has nil scene")

        // Subclassing open classes works, and the getter dispatches to an override
        let customScene: VFXScene = CustomScene()
        check(customScene.effects.count == 1, "open override of effects called")
        check((CustomEffect(label: "spark") as VFXEffect).scene == nil, "subclass effect has nil scene")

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
