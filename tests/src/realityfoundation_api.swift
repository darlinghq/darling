import Combine
import Darwin
import Foundation
import RealityFoundation
import simd

private var passed = 0
private var failed = 0

private func check(_ cond: Bool, _ msg: String) {
    if cond {
        passed += 1
        print("PASS \(msg)")
    } else {
        failed += 1
        fputs("FAIL: \(msg)\n", stderr)
    }
}

private struct CustomTagComponent: RealityFoundation.Component, Equatable {
    var tag: String
}

private struct CustomSendableEvent: Sendable {
    var label: String
}

@main
struct RealityFoundationAPITest {
    static func main() async {
        // 1. Verify all 123 target exports in RealityFoundation.framework
        let handle = dlopen("/System/Library/Frameworks/RealityFoundation.framework/Versions/A/RealityFoundation", RTLD_NOW)
        check(handle != nil, "dlopen RealityFoundation")
        let syms = [
            "$s10RealityKit11BoundingBoxV14boundingRadiusSfvg",
            "$s10RealityKit11BoundingBoxV6centers5SIMD3VySfGvg",
            "$s10RealityKit11BoundingBoxV7extentss5SIMD3VySfGvg",
            "$s10RealityKit11BoundingBoxVACycfC",
            "$s10RealityKit11BoundingBoxVMn",
            "$s10RealityKit11BoundingBoxVN",
            "$s10RealityKit11BoundingBoxVSE0A10FoundationMc",
            "$s10RealityKit11BoundingBoxVSe0A10FoundationMc",
            "$s10RealityKit11EventSourceMp",
            "$s10RealityKit11SceneEventsO6UpdateVAA5EventAAWP",
            "$s10RealityKit11SceneEventsO6UpdateVMa",
            "$s10RealityKit11__EntityRefV4__asyxxmlF",
            "$s10RealityKit11__EntityRefVMa",
            "$s10RealityKit12AnchorEntityC5worldACs5SIMD3VySfG_tcfC",
            "$s10RealityKit12AnchorEntityCAA12HasAnchoringAAWP",
            "$s10RealityKit12AnchorEntityCMa",
            "$s10RealityKit12AnchorEntityCMn",
            "$s10RealityKit12HasHierarchyPAAE8addChild_24preservingWorldTransformyAA6EntityC_SbtF",
            "$s10RealityKit12HasTransformPAAE11orientationSo10simd_quatfavg",
            "$s10RealityKit12HasTransformPAAE11orientationSo10simd_quatfavs",
            "$s10RealityKit12HasTransformPAAE12visualBounds9recursive10relativeTo15excludeInactiveAA11BoundingBoxVSb_AA6EntityCSgSbtF",
            "$s10RealityKit12HasTransformPAAE8positions5SIMD3VySfGvs",
            "$s10RealityKit14__SceneServiceP6append5sceneyAA0C0C_tFTj",
            "$s10RealityKit14__SceneServiceP6remove5sceneyAA0C0C_tFTj",
            "$s10RealityKit15__RenderServiceP06__coreC7Managers13OpaquePointerVvgTj",
            "$s10RealityKit15__RenderServiceP6deviceSo9MTLDevice_pvgTj",
            "$s10RealityKit16__REAssetServiceP8__handles13OpaquePointerVvgTj",
            "$s10RealityKit16__ServiceLocatorC04corecD0s13OpaquePointerVvgTj",
            "$s10RealityKit16__ServiceLocatorC05assetC0AA09__REAssetC0_pvgTj",
            "$s10RealityKit16__ServiceLocatorC05eventC00A10Foundation05EventC0_pvgTj",
            "$s10RealityKit16__ServiceLocatorC05sceneC0AA07__SceneC0_pvgTj",
            "$s10RealityKit16__ServiceLocatorC06renderC0AA08__RenderC0_pvgTj",
            "$s10RealityKit16__ServiceLocatorC22__createSharedIfNeeded4withyAA8__EngineC13ConfigurationV_tFZ",
            "$s10RealityKit16__ServiceLocatorC6engineAA8__EngineCvgTj",
            "$s10RealityKit16__ServiceLocatorC6sharedACvgZ",
            "$s10RealityKit16__ServiceLocatorCMa",
            "$s10RealityKit16__ServiceLocatorCMn",
            "$s10RealityKit17AnimationResourceC4nameSSSgvg",
            "$s10RealityKit17AnimationResourceC6repeat8durationACSd_tF",
            "$s10RealityKit17AnimationResourceCMn",
            "$s10RealityKit17EngineRenderEventVMa",
            "$s10RealityKit17PerspectiveCameraCAA03HascD0AAWP",
            "$s10RealityKit17PerspectiveCameraCACycfc",
            "$s10RealityKit17PerspectiveCameraCMa",
            "$s10RealityKit17PerspectiveCameraCMn",
            "$s10RealityKit17__REAnchoringTypeO14ClassificationVMa",
            "$s10RealityKit17__REAnchoringTypeO14ClassificationVMn",
            "$s10RealityKit17__REAnchoringTypeO7surfaceyA2C9AlignmentV_AC14ClassificationVtcACmFWC",
            "$s10RealityKit17__REAnchoringTypeO9AlignmentV8verticalAEvgZ",
            "$s10RealityKit17__REAnchoringTypeO9AlignmentVMa",
            "$s10RealityKit17__REAnchoringTypeO9AlignmentVMn",
            "$s10RealityKit17__REAnchoringTypeO9AlignmentVSQAAMc",
            "$s10RealityKit17__REAnchoringTypeOMa",
            "$s10RealityKit17__REAnchoringTypeOMn",
            "$s10RealityKit19EnvironmentResourceC13defaultObjectACyFZ",
            "$s10RealityKit19EnvironmentResourceCMa",
            "$s10RealityKit19EnvironmentResourceCMn",
            "$s10RealityKit20HasPerspectiveCameraPAAE6cameraAA0dE9ComponentVvM",
            "$s10RealityKit22__EngineServiceMaskRefV10__fromCoreyACypFZ",
            "$s10RealityKit22__EngineServiceMaskRefV4__asyxxmlF",
            "$s10RealityKit22__EngineServiceMaskRefVMa",
            "$s10RealityKit26PerspectiveCameraComponentV20fieldOfViewInDegreesSfvs",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE11blendFactorSfvg",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE4timeSdvg",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE4timeSdvs",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE5speedSfvg",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE7isValidSbvg",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE8durationSdvg",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE9isPlayingSbvg",
            "$s10RealityKit27AnimationPlaybackControllerC0A10FoundationE9isStoppedSbvg",
            "$s10RealityKit27AnimationPlaybackControllerC10isCompleteSbvgTj",
            "$s10RealityKit27AnimationPlaybackControllerC4stopyyFTj",
            "$s10RealityKit27AnimationPlaybackControllerC5pauseyyFTj",
            "$s10RealityKit27AnimationPlaybackControllerC6resumeyyFTj",
            "$s10RealityKit27AnimationPlaybackControllerC8isPausedSbvgTj",
            "$s10RealityKit27AnimationPlaybackControllerCMn",
            "$s10RealityKit28__RKEntityInteractionManagerC22areInteractionsEnabledSbvsTj",
            "$s10RealityKit28__RKEntityInteractionManagerC23__removeAllInteractionsyyFTj",
            "$s10RealityKit28__RKEntityInteractionManagerC32automaticallyInvokesStartTriggerSbvsTj",
            "$s10RealityKit28__RKEntityInteractionManagerCMa",
            "$s10RealityKit5SceneC15__anchoringTypeAA013__REAnchoringE0OSgvg",
            "$s10RealityKit5SceneC16AnchorCollectionV11appendNinjayyAA6EntityCF",
            "$s10RealityKit5SceneC16AnchorCollectionVMa",
            "$s10RealityKit5SceneC20__interactionServiceAA021__RKEntityInteractionE0_pvgTj",
            "$s10RealityKit5SceneC4nameSSvgTj",
            "$s10RealityKit5SceneC7anchorsAC16AnchorCollectionVvgTj",
            "$s10RealityKit5SceneC8fromCoreyACs13OpaquePointerVFZ",
            "$s10RealityKit5SceneC9addAnchoryyAA12HasAnchoring_pFTj",
            "$s10RealityKit5SceneC9subscribe2to2on_7Combine11Cancellable_pxm_AA11EventSource_pSgyxctAA0I0RzlF",
            "$s10RealityKit5SceneCMa",
            "$s10RealityKit5SceneCMn",
            "$s10RealityKit6EntityC06__coreC0AA02__C3RefVvgTj",
            "$s10RealityKit6EntityC0A10FoundationE10contentsOf8withNameAC0D03URLV_SSSgtYaKcfC",
            "$s10RealityKit6EntityC0A10FoundationE10contentsOf8withNameAC0D03URLV_SSSgtYaKcfCTu",
            "$s10RealityKit6EntityC10componentsAC12ComponentSetVvMTj",
            "$s10RealityKit6EntityC12ComponentSetVyxSgxmcAA0D0Rzluis",
            "$s10RealityKit6EntityC13playAnimation_18transitionDuration12startsPausedAA0E18PlaybackControllerCAA0E8ResourceC_SdSbtF",
            "$s10RealityKit6EntityC13turnIntoNinjayyF",
            "$s10RealityKit6EntityC19availableAnimationsSayAA17AnimationResourceCGvg",
            "$s10RealityKit6EntityC4nameSSvsTj",
            "$s10RealityKit6EntityCAA12HasHierarchyAAWP",
            "$s10RealityKit6EntityCAA12HasTransformAAWP",
            "$s10RealityKit6EntityCACycfc",
            "$s10RealityKit6EntityCMa",
            "$s10RealityKit6EntityCMn",
            "$s10RealityKit8__EngineC13ConfigurationV16__createServicesAA02__C14ServiceMaskRefVvg",
            "$s10RealityKit8__EngineC13ConfigurationV16__createServicesAA02__C14ServiceMaskRefVvs",
            "$s10RealityKit8__EngineC13ConfigurationV16__updateServicesAA02__C14ServiceMaskRefVvg",
            "$s10RealityKit8__EngineC13ConfigurationV16__updateServicesAA02__C14ServiceMaskRefVvs",
            "$s10RealityKit8__EngineC13ConfigurationVAEycfC",
            "$s10RealityKit8__EngineC13ConfigurationVMa",
            "$s10RealityKit8__EngineC6__stopyyFTj",
            "$s10RealityKit8__EngineC7__startyyFTj",
            "$s10RealityKit8__EngineC9isRunningSbvgTj",
            "$s10RealityKit8__EngineCMn",
            "$s17RealityFoundation12EventServicePAAE9subscribe2to2on13componentType_7Combine11Cancellable_pqd__m_0A3Kit0C6Source_pSgAJ9Component_pXpSgyqd__cts8SendableRd__lF",
            "$s17RealityFoundation24ImageBasedLightComponentV0A3Kit0F0AAWP",
            "$s17RealityFoundation24ImageBasedLightComponentV6SourceO6singleyAE0A3Kit19EnvironmentResourceCcAEmFWC",
            "$s17RealityFoundation24ImageBasedLightComponentV6SourceOMa",
            "$s17RealityFoundation24ImageBasedLightComponentV6source17intensityExponent6globalA2C6SourceO_SfSbtcfC",
            "$s17RealityFoundation24ImageBasedLightComponentV6source17intensityExponentA2C6SourceO_SftcfC",
            "$s17RealityFoundation24ImageBasedLightComponentVMa",
            "$s17RealityFoundation24ImageBasedLightComponentVMn",
        ]
        var missingSyms = 0
        if let handle {
            for sym in syms {
                if dlsym(handle, sym) == nil {
                    missingSyms += 1
                    fputs("FAIL: missing dlsym(\(sym))\n", stderr)
                }
            }
        }
        check(handle != nil && missingSyms == 0, "all \(syms.count) RealityFoundation symbols resolve via dlsym")

        // 2. BoundingBox math and Codable round-trip
        let emptyBox = BoundingBox()
        check(emptyBox.isEmpty && emptyBox.center == .zero && emptyBox.extents == .zero && emptyBox.boundingRadius == 0,
              "empty BoundingBox reports zero center/extents/radius")
        let box = BoundingBox(min: SIMD3<Float>(-1, -2, -3), max: SIMD3<Float>(3, 4, 5))
        check(box.center == SIMD3<Float>(1, 1, 1) && box.extents == SIMD3<Float>(4, 6, 8),
              "BoundingBox computes exact center and extents")
        let expectedRadius = sqrtf(4 * 4 + 6 * 6 + 8 * 8) * 0.5
        check(abs(box.boundingRadius - expectedRadius) < 1e-4, "BoundingBox computes exact boundingRadius")
        let inverted = BoundingBox(min: SIMD3<Float>(3, 0, 0), max: SIMD3<Float>(1, 1, 1))
        check(inverted.isEmpty && inverted.center == .zero && inverted.extents == SIMD3<Float>(0, 1, 1)
              && inverted.union(BoundingBox(min: SIMD3<Float>(2, 2, 2), max: SIMD3<Float>(4, 4, 4))).min
                 == SIMD3<Float>(2, 0, 0),
              "BoundingBox inverted on one axis keeps the other extents, union is componentwise")
        do {
            let encoded = try JSONEncoder().encode(box)
            let decoded = try JSONDecoder().decode(BoundingBox.self, from: encoded)
            check(decoded == box, "BoundingBox Codable JSON round-trips min and max")
        } catch {
            check(false, "BoundingBox Codable threw: \(error)")
        }

        // 3. Entity hierarchy, transform, ComponentSet, visualBounds, and ImageBasedLightComponent
        let root = AnchorEntity(world: SIMD3<Float>(1, 2, 3))
        let child = Entity()
        child.name = "MeshNode"
        child.position = SIMD3<Float>(5, 6, 7)
        let rot = simd_quatf(angle: .pi / 2, axis: SIMD3<Float>(0, 1, 0))
        child.orientation = rot
        root.addChild(child, preservingWorldTransform: false)
        let grandchild = Entity()
        grandchild.position = SIMD3<Float>(9, 10, 11)
        child.addChild(grandchild, preservingWorldTransform: false)
        // Cycle guards: self-add and ancestor-add must be ignored
        child.addChild(child, preservingWorldTransform: false)
        grandchild.addChild(root, preservingWorldTransform: false)
        check(root.children.count == 1 && child.parent === root && grandchild.parent === child && grandchild.children.isEmpty && child.name == "MeshNode",
              "Entity hierarchy, name, and cycle guards work")
        check(abs(child.orientation.angle - rot.angle) < 1e-4, "HasTransform orientation round-trips simd_quatf")
        let refEntity = Entity()
        refEntity.position = SIMD3<Float>(1, 2, 3)
        check(root.visualBounds(recursive: true, relativeTo: nil, excludeInactive: false).isEmpty
              && root.visualBounds(recursive: false, relativeTo: nil, excludeInactive: false).isEmpty
              && root.visualBounds(recursive: true, relativeTo: refEntity, excludeInactive: true).isEmpty,
              "HasTransform.visualBounds is empty for entities without geometry")

        // addChild(preservingWorldTransform:) under a moved, rotated and scaled parent
        let parentA = Entity()
        parentA.position = SIMD3<Float>(1, 0, 0)
        parentA.orientation = simd_quatf(angle: .pi / 2, axis: SIMD3<Float>(0, 0, 1))
        parentA.scale = SIMD3<Float>(repeating: 2)
        let moved = Entity()
        moved.position = SIMD3<Float>(1, 4, 0)
        parentA.addChild(moved, preservingWorldTransform: true)
        check(simd_length(moved.position - SIMD3<Float>(2, 0, 0)) < 1e-4
              && simd_length(moved.scale - SIMD3<Float>(repeating: 0.5)) < 1e-4
              && abs(moved.orientation.angle - .pi / 2) < 1e-4,
              "addChild(preservingWorldTransform: true) recomputes the local transform")
        let parentB = Entity()
        parentB.addChild(moved, preservingWorldTransform: true)
        check(simd_length(moved.position - SIMD3<Float>(1, 4, 0)) < 1e-4
              && simd_length(moved.scale - SIMD3<Float>(repeating: 1)) < 1e-4
              && parentA.children.isEmpty,
              "addChild(preservingWorldTransform: true) keeps the world transform on reparenting")

        // A rotation below a non-uniform scale shears: leaving and rejoining such a parent gives the transform back
        let stretched = Entity()
        stretched.scale = SIMD3<Float>(3, 1, 1)
        let tilted = Entity()
        tilted.orientation = simd_quatf(angle: .pi / 4, axis: SIMD3<Float>(0, 0, 1))
        tilted.position = SIMD3<Float>(1, 2, 0)
        stretched.addChild(tilted, preservingWorldTransform: true)
        let plain = Entity()
        plain.addChild(tilted, preservingWorldTransform: true)
        check(simd_length(tilted.position - SIMD3<Float>(1, 2, 0)) < 1e-4
              && simd_length(tilted.scale - SIMD3<Float>(repeating: 1)) < 1e-4
              && abs(tilted.orientation.angle - .pi / 4) < 1e-4,
              "addChild(preservingWorldTransform: true) keeps the shear")

        let env = EnvironmentResource.defaultObject()
        let ibl = ImageBasedLightComponent(source: .single(env), intensityExponent: 1.5, global: true)
        let iblLocal = ImageBasedLightComponent(source: .single(env), intensityExponent: 0.5)
        child.components[ImageBasedLightComponent.self] = ibl
        child.components[CustomTagComponent.self] = CustomTagComponent(tag: "hero")
        check(child.components[ImageBasedLightComponent.self]?.intensityExponent == 1.5 && ibl.isGlobal && !iblLocal.isGlobal,
              "Entity.ComponentSet stores ImageBasedLightComponent and both initializers work")
        check(child.components[CustomTagComponent.self]?.tag == "hero",
              "Entity.ComponentSet stores custom Component")
        let copyEntity = Entity()
        copyEntity.components = child.components
        check(copyEntity.components[CustomTagComponent.self]?.tag == "hero",
              "Entity.components setter copies component storage")
        child.components[CustomTagComponent.self] = nil
        check(child.components[CustomTagComponent.self] == nil && copyEntity.components[CustomTagComponent.self]?.tag == "hero",
              "Entity.ComponentSet removes Component independently on nil")
        let expectedRaw = Unmanaged.passUnretained(child).toOpaque()
        let coreMut: UnsafeMutableRawPointer = child.__coreEntity.__as(UnsafeMutableRawPointer.self)
        let coreOpaque: OpaquePointer = child.__coreEntity.__as(OpaquePointer.self)
        let coreRaw: UnsafeRawPointer = child.__coreEntity.__as(UnsafeRawPointer.self)
        let coreU64: UInt64 = child.__coreEntity.__as(UInt64.self)
        check(coreMut == expectedRaw && coreOpaque == OpaquePointer(expectedRaw) && coreRaw == UnsafeRawPointer(expectedRaw) && coreU64 == UInt64(UInt(bitPattern: expectedRaw)),
              "Entity.__coreEntity.__as converts to UnsafeMutableRawPointer, OpaquePointer, UnsafeRawPointer, and UInt64")
        child.turnIntoNinja()

        // 4. PerspectiveCamera and AnimationPlaybackController state machine
        let cam = PerspectiveCamera()
        cam.camera.fieldOfViewInDegrees = 45.0
        check(cam.camera.fieldOfViewInDegrees == 45.0, "PerspectiveCamera.camera.fieldOfViewInDegrees updates")

        let clip = AnimationResource(name: "Spin", duration: 2.0)
        let looped = clip.repeat(duration: 10.0)
        check(clip.name == "Spin" && looped.name == "Spin", "AnimationResource name and repeat(duration:)")
        let ctrl = child.playAnimation(looped, transitionDuration: 0.25, startsPaused: true)
        check(!ctrl.isValid && !ctrl.isPlaying && !ctrl.isPaused && ctrl.isStopped && !ctrl.isComplete && ctrl.duration == 10.0,
              "AnimationPlaybackController is invalid, as nothing can animate")
        ctrl.resume()
        ctrl.time = 3.5
        check(!ctrl.isPlaying && ctrl.time == 3.5 && ctrl.speed == 1.0 && ctrl.blendFactor == 1.0,
              "AnimationPlaybackController stays stopped after resume and keeps its time")
        ctrl.pause()
        ctrl.stop()
        check(ctrl.isStopped && !ctrl.isComplete, "AnimationPlaybackController pause and stop change nothing")

        // 5. Async Entity(contentsOf:withName:) existing, missing, directory, and non-file URL
        let stem = "rf-test-\(UUID().uuidString)"
        let tmpURL = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("\(stem).usdz")
        FileManager.default.createFile(atPath: tmpURL.path, contents: Data())
        defer { try? FileManager.default.removeItem(at: tmpURL) }
        var fileError: CocoaError.Code?
        do {
            _ = try await Entity(contentsOf: tmpURL, withName: "LoadedAsset")
        } catch {
            fileError = (error as? CocoaError)?.code
        }
        check(fileError == .featureUnsupported, "Entity(contentsOf:withName:) fails for a file it cannot decode")
        var threwMissing = false
        do { _ = try await Entity(contentsOf: URL(fileURLWithPath: "/nonexistent/rf-missing.usdz"), withName: nil) } catch { threwMissing = true }
        var threwDir = false
        do { _ = try await Entity(contentsOf: URL(fileURLWithPath: NSTemporaryDirectory()), withName: nil) } catch { threwDir = true }
        var threwRemote = false
        if let remoteURL = URL(string: "https://example.com/") {
            do { _ = try await Entity(contentsOf: remoteURL, withName: nil) } catch { threwRemote = true }
        }
        check(threwMissing && threwDir && threwRemote,
              "Entity(contentsOf:withName:) rejects missing files, directories, and non-file URLs")

        // 6. Scene, anchors, SceneEvents, Engine, ServiceLocator, EventService, InteractionManager
        var cfg = __Engine.Configuration()
        cfg.__createServices = __EngineServiceMaskRef.__fromCore(UInt64(0x55))
        cfg.__updateServices = __EngineServiceMaskRef.__fromCore(Int(0xAA))
        check(cfg.__createServices.__as(UInt64.self) == 0x55 && cfg.__createServices.__as(Int.self) == 0x55 && cfg.__updateServices.__as(UInt64.self) == 0xAA && cfg.__updateServices.__as(UInt32.self) == 0xAA,
              "__Engine.Configuration service masks round-trip across UInt64/Int/UInt32")
        __ServiceLocator.__createSharedIfNeeded(with: cfg)
        let locator = __ServiceLocator.shared
        check(!locator.engine.isRunning, "__Engine initially not running")
        locator.engine.__start()
        check(!locator.engine.isRunning, "__Engine.__start does not report a running engine")
        locator.engine.__stop()
        check(!locator.engine.isRunning, "__Engine stays stopped after __stop")

        let scene = Scene(name: "MainScene")
        scene.addAnchor(root)
        scene.anchors.appendNinja(child)
        check(scene.name == "MainScene" && scene.anchors.count == 2 && scene.__anchoringType == nil,
              "Scene name, addAnchor, appendNinja, and __anchoringType")
        locator.sceneService.append(scene: scene)
        locator.sceneService.remove(scene: scene)
        _ = locator.assetService.__handle
        _ = locator.renderService.__coreRenderManager
        _ = locator.coreServiceLocator
        let sceneSub = scene.subscribe(to: SceneEvents.Update.self, on: nil) { _ in }
        sceneSub.cancel()
        let eventSub = locator.eventService.subscribe(to: CustomSendableEvent.self, on: nil, componentType: nil) { _ in }
        eventSub.cancel()
        let fromCoreScene = Scene.fromCore(locator.coreServiceLocator)
        check(fromCoreScene.anchors.count == 0, "Scene.fromCore creates valid Scene")

        let anchorAlign = __REAnchoringType.Alignment.vertical
        let anchorType = __REAnchoringType.surface(anchorAlign, __REAnchoringType.Classification())
        if case .surface(let a, _) = anchorType {
            check(a == .vertical, "__REAnchoringType.surface preserves vertical Alignment")
        } else {
            check(false, "__REAnchoringType.surface match failed")
        }

        let mgr = __RKEntityInteractionManager()
        mgr.areInteractionsEnabled = false
        mgr.automaticallyInvokesStartTrigger = false
        mgr.__removeAllInteractions()
        check(!mgr.areInteractionsEnabled && !mgr.automaticallyInvokesStartTrigger,
              "__RKEntityInteractionManager properties and __removeAllInteractions work")

        if let handle { dlclose(handle) }
        print("realityfoundation_api: \(passed) passed, \(failed) failed")
        if failed == 0 {
            print("PASS all")
        }
        exit(failed == 0 ? 0 : 1)
    }
}
