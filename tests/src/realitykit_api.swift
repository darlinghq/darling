// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Darwin
import Foundation
import RealityKit

private var passed = 0
private var failed = 0

private func check(_ condition: Bool, _ label: String) {
    if condition {
        passed += 1
    } else {
        failed += 1
        print("FAIL: \(label)")
    }
}

private final class CustomARView: ARView {
    var snapshotCalled = false

    override func snapshot(saveToHDR: Bool, completion: @escaping (NSImage?) -> Void) {
        snapshotCalled = true
        super.snapshot(saveToHDR: saveToHDR, completion: completion)
    }
}

@main
struct RealityKitAPITest {
    static func main() {
        // 1. ARView creation and Scene (re-exported from RealityFoundation via RealityKit)
        let view = ARView(frame: NSRect(x: 0, y: 0, width: 320, height: 240))
        check(view.frame.width == 320 && view.frame.height == 240, "ARView init(frame:)")
        check(view.scene === view.scene, "ARView.scene stable instance")

        // 2. Re-exported RealityFoundation types through RealityKit
        let anchor = AnchorEntity(world: SIMD3<Float>(1, 2, 3))
        let camera = PerspectiveCamera()
        anchor.addChild(camera)
        view.scene.addAnchor(anchor)
        check(view.scene.anchors.count == 1, "ARView.scene.addAnchor via re-exported RealityFoundation")
        let box = BoundingBox(min: SIMD3<Float>(0, 0, 0), max: SIMD3<Float>(2, 4, 6))
        check(box.center == SIMD3<Float>(1, 2, 3), "BoundingBox via re-exported RealityFoundation")

        // 3. Runtime dyld LC_REEXPORT_DYLIB lookup through RealityKit
        if let rkHandle = dlopen("/System/Library/Frameworks/RealityKit.framework/Versions/A/RealityKit", RTLD_LAZY) {
            let sceneMa = dlsym(rkHandle, "$s10RealityKit5SceneCMa")
            check(sceneMa != nil, "dlsym resolves RealityFoundation Scene metadata through RealityKit LC_REEXPORT_DYLIB")
            dlclose(rkHandle)
        } else {
            check(false, "dlopen RealityKit.framework succeeded")
        }

        // 4. ARView.Environment, Background.color(_:), and layer backgroundColor synchronization
        check(view.environment.background == .default, "ARView.environment.background defaults to .default")
        let redBg = ARView.Environment.Background.color(.red)
        let blueBg = ARView.Environment.Background.color(.blue)
        check(redBg == .color(.red) && redBg != blueBg && redBg != .default, "ARView.Environment.Background.color Equatable")

        view.wantsLayer = true
        check(view.layer != nil, "ARView wantsLayer creates backing layer")
        view.environment.background = redBg
        check(view.environment.background == redBg && view.layer?.backgroundColor != nil, "ARView.environment.background sets layer.backgroundColor")
        view.environment.background = blueBg
        check(view.environment.background == blueBg && view.layer?.backgroundColor != nil, "ARView.environment.background updates layer.backgroundColor")
        view.environment.background = .default
        check(view.environment.background == .default && view.layer?.backgroundColor == nil, "ARView.environment.background clears layer.backgroundColor on .default")

        // 5. ARView.snapshot(saveToHDR:completion:) reports nil cleanly (no fabricated image)
        var snapshotCount = 0
        var receivedImage: NSImage? = NSImage()
        view.snapshot(saveToHDR: false) { image in
            snapshotCount += 1
            receivedImage = image
        }
        check(snapshotCount == 1 && receivedImage == nil, "ARView.snapshot(saveToHDR: false) invokes completion(nil)")

        var hdrCount = 0
        var hdrImage: NSImage? = NSImage()
        view.snapshot(saveToHDR: true) { image in
            hdrCount += 1
            hdrImage = image
        }
        check(hdrCount == 1 && hdrImage == nil, "ARView.snapshot(saveToHDR: true) invokes completion(nil)")

        // 6. Subclassing ARView (verifies open class + dispatch thunks)
        let custom = CustomARView(frame: NSRect(x: 0, y: 0, width: 100, height: 100))
        var customResult: NSImage? = NSImage()
        custom.snapshot(saveToHDR: false) { customResult = $0 }
        check(custom.snapshotCalled && customResult == nil, "ARView subclass override snapshot")

        if failed == 0 {
            print("PASS: RealityKit (\(passed) checks)")
            exit(0)
        } else {
            print("FAILED: \(failed) of \(passed + failed) checks")
            exit(1)
        }
    }
}
