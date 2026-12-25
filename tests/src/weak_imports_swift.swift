// Copyright (C) 2026 Lubos Dolezel
//
// Swift API that applications built for current macOS import weakly, on a system with no iCloud account, no speech
// assets and no app extensions. 64-bit only: the Swift runtime has no i386 slice.

import Accessibility
import Darwin
import ExtensionFoundation
import Foundation
import ScreenCaptureKit
import Speech

var failures = 0
func check(_ condition: Bool, _ label: String) {
    print(condition ? "ok:" : "FAIL:", label)
    if !condition { failures += 1 }
}

let exports: [(String, [String])] = [
    ("/System/Library/Frameworks/Accessibility.framework/Versions/A/Accessibility", [
        "$sSo21AccessibilitySettingsV0A0E21animatedImagesEnabledSbvgZ",
        "$sSo21AccessibilitySettingsV0A0E42animatedImagesEnabledDidChangeNotificationSo18NSNotificationNameavgZ",
    ]),
    ("/System/Library/Frameworks/CloudKit.framework/Versions/A/CloudKit", [
        "$sSo10CKDatabaseC8CloudKitE13_deleteRecord6withIDSo08CKRecordG0CAG_tYaKF",
        "$sSo10CKDatabaseC8CloudKitE13_deleteRecord6withIDSo08CKRecordG0CAG_tYaKFTu",
        "$sSo10CKDatabaseC8CloudKitE5_saveySo14CKSubscriptionCAFYaKF",
        "$sSo10CKDatabaseC8CloudKitE5_saveySo14CKSubscriptionCAFYaKFTu",
        "$sSo10CKDatabaseC8CloudKitE5_saveySo8CKRecordCAFYaKF",
        "$sSo10CKDatabaseC8CloudKitE5_saveySo8CKRecordCAFYaKFTu",
    ]),
    ("/System/Library/Frameworks/ExtensionFoundation.framework/Versions/A/ExtensionFoundation", [
        "$s19ExtensionFoundation03AppA5PointV10DefinitionV10buildBlockyA2C4NameV_xxQptRvzAC9AttributeRzlFZ",
        "$s19ExtensionFoundation03AppA5PointV13UserInterfaceVAC9AttributeAAWP",
        "$s19ExtensionFoundation03AppA5PointV13UserInterfaceVMa",
        "$s19ExtensionFoundation03AppA5PointV13UserInterfaceVyAESbcfC",
        "$s19ExtensionFoundation03AppA5PointV4NameVMa",
        "$s19ExtensionFoundation03AppA5PointV4NameVyAEs12StaticStringVcfC",
        "$s19ExtensionFoundation03AppA5PointV7MonitorC03appaD0AeC_tYaKcfC",
        "$s19ExtensionFoundation03AppA5PointV7MonitorC03appaD0AeC_tYaKcfCTu",
        "$s19ExtensionFoundation03AppA5PointV7MonitorC10identitiesSayAA0cA8IdentityVGvg",
        "$s19ExtensionFoundation03AppA5PointV7MonitorCMa",
        "$s19ExtensionFoundation03AppA5PointVMa",
    ]),
    ("/System/Library/Frameworks/Metal.framework/Versions/A/Metal", [
        "OBJC_CLASS_$_MTLMeshRenderPipelineDescriptor",
    ]),
    ("/System/Library/Frameworks/Network.framework/Versions/A/Network", [
        "nw_proxy_config_add_match_domain",
        "nw_proxy_config_create_http_connect",
    ]),
    ("/System/Library/Frameworks/ScreenCaptureKit.framework/Versions/A/ScreenCaptureKit", [
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationV07allowedF5ModesSo0deF4ModeVvs",
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationV29allowsChangingSelectedContentSbvs",
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationVACycfC",
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationVMa",
        "$sSo22SCContentSharingPickerC16ScreenCaptureKitE20defaultConfigurationAC0abcH0Vvs",
    ]),
    ("/System/Library/Frameworks/Speech.framework/Versions/A/Speech", [
        "$sSo17SFSpeechErrorCodeV6SpeechE28tooManyAssetLocalesAllocatedABvgZ",
    ]),
    ("/System/iOSSupport/System/Library/Frameworks/ExtensionKit.framework/Versions/A/ExtensionKit", [
        "$sSo20EXHostViewControllerC12ExtensionKitE13ConfigurationV03appD07sceneIDAE0D10Foundation03AppD8IdentityV_SStcfC",
        "$sSo20EXHostViewControllerC12ExtensionKitE13ConfigurationVMa",
        "$sSo20EXHostViewControllerC12ExtensionKitE13ConfigurationVMn",
        "$sSo20EXHostViewControllerC12ExtensionKitE13configurationAbCE13ConfigurationVSgvs",
        "OBJC_CLASS_$_EXHostViewController",
    ]),
    ("/System/iOSSupport/System/Library/Frameworks/PhotosUI.framework/Versions/A/PhotosUI", [
        "$s8PhotosUI12PHPickerModeV7defaultACvgZ",
        "$s8PhotosUI12PHPickerModeVMa",
        "$s8PhotosUI21PHPickerConfigurationV20disabledCapabilitiesSo0cF0Vvs",
        "$s8PhotosUI21PHPickerConfigurationV26edgesWithoutContentMarginsSo21NSDirectionalRectEdgeVvs",
        "$s8PhotosUI21PHPickerConfigurationV4modeAA0C4ModeVvs",
    ]),
    ("/System/iOSSupport/System/Library/Frameworks/ScreenCaptureKit.framework/Versions/A/ScreenCaptureKit", [
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationV07allowedF5ModesSo0deF4ModeVvs",
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationV29allowsChangingSelectedContentSbvs",
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationVACycfC",
        "$s16ScreenCaptureKit35SCContentSharingPickerConfigurationVMa",
        "$sSo22SCContentSharingPickerC16ScreenCaptureKitE20defaultConfigurationAC0abcH0Vvs",
    ]),
    ("/System/iOSSupport/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI", [
        "$s7SwiftUI4ViewPAAE17onContinuousHover15coordinateSpace7performQrAA010CoordinateH0O_yAA0F5PhaseOctF",
        "$s7SwiftUI4ViewPAAE17onContinuousHover15coordinateSpace7performQrAA010CoordinateH0O_yAA0F5PhaseOctFQOMQ",
        "$s7SwiftUI7SectionV6create10isExpanded7content6header6footerACyxq_q0_GAA7BindingVySbGSg_q_xq0_tFZ",
    ]),
    ("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/Versions/A/UIKit", [
        "$sSo26UIViewControllerTransitionC5UIKitE4zoom7options27sourceBarButtonItemProviderABXDSo06UIZoomC7OptionsCSg_So05UIBariJ0CSgSo0lc10SourceViewK7ContextCctFZ",
    ]),
    ("/System/iOSSupport/System/Library/Frameworks/_Translation_SwiftUI.framework/Versions/A/_Translation_SwiftUI", [
        "$s7SwiftUI4ViewP013_Translation_aB0E15translationTask_6actionQr0D00D7SessionC13ConfigurationVSg_yAIYactF",
        "$s7SwiftUI4ViewP013_Translation_aB0E15translationTask_6actionQr0D00D7SessionC13ConfigurationVSg_yAIYactFQOMQ",
    ]),
    ("/usr/lib/libsqlite3.dylib", [
        "sqlite3_vtab_in",
        "sqlite3_vtab_in_first",
        "sqlite3_vtab_in_next",
    ]),
    ("/usr/lib/libxar.1.dylib", [
        "xar_get_safe_path",
    ]),
    ("/usr/lib/swift/libswiftAVFoundation.dylib", [
        "$s12AVFoundation22AVPartialAsyncPropertyC15backDeployedKeySSvg",
        "$s12AVFoundation22AVPartialAsyncPropertyC18keyFromDescriptionSSvg",
    ]),
    ("/usr/lib/swift/libswiftCallKit.dylib", [
        "_swift_FORCE_LOAD_$_swiftCallKit",
    ]),
    ("/usr/lib/swift/libswiftCoreMIDI.dylib", [
        "_swift_FORCE_LOAD_$_swiftCoreMIDI",
    ]),
    ("/usr/lib/swift/libswiftExtensionFoundation.dylib", [
        "$s19ExtensionFoundation03AppA8IdentityVMa",
        "$s19ExtensionFoundation03AppA8IdentityVMn",
    ]),
    ("/usr/lib/swift/libswiftPassKit.dylib", [
        "_swift_FORCE_LOAD_$_swiftPassKit",
    ]),
]

@main
struct WeakImportsTest {
    static func main() async throws {
        check(SFSpeechError.Code.assetLocaleNotAllocated.rawValue == 10, "assetLocaleNotAllocated")
        check(SFSpeechError.Code.tooManyAssetLocalesAllocated.rawValue == 11, "tooManyAssetLocalesAllocated")

        check(AccessibilitySettings.animatedImagesEnabled, "animated images are enabled")
        check(AccessibilitySettings.animatedImagesEnabledDidChangeNotification.rawValue
              == "com.apple.accessibility.reduce.motion.autoplay.animated.images.status", "notification name")

        let configuration = SCContentSharingPickerConfiguration()
        check(configuration.allowedPickerModes == .singleWindow, "picker mode")
        check(configuration.excludedWindowIDs.isEmpty && configuration.excludedBundleIDs.isEmpty, "no exclusions")
        check(!configuration.allowsChangingSelectedContent, "selection cannot change")

        // Every symbol can be resolved, also those that no code here calls (the SDK a test builds against does not
        // declare all of them). A library that this build of Darling leaves out is skipped.
        for (library, symbols) in exports {
            guard let handle = dlopen(library, RTLD_NOW) else {
                check(access(library, F_OK) != 0, "\(library) loads")
                print("skipped:", library)
                continue
            }
            for symbol in symbols {
                check(dlsym(handle, symbol) != nil, "\(library) exports \(symbol)")
            }
        }

        let monitor = AppExtensionPoint.Monitor()
        check(monitor.identities.isEmpty, "no app extensions")

        exit(failures == 0 ? 0 : 1)
    }
}
