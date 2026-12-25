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

@main
struct WeakImportsTest {
    static func main() async throws {
        check(SFSpeechErrorCode.assetLocaleNotAllocated.rawValue == 10, "assetLocaleNotAllocated")
        check(SFSpeechErrorCode.tooManyAssetLocalesAllocated.rawValue == 11, "tooManyAssetLocalesAllocated")

        check(AccessibilitySettings.animatedImagesEnabled, "animated images are enabled")
        check(AccessibilitySettings.animatedImagesEnabledDidChangeNotification.rawValue
              == "com.apple.accessibility.reduce.motion.autoplay.animated.images.status", "notification name")

        let configuration = SCContentSharingPickerConfiguration()
        check(configuration.allowedPickerModes == .singleWindow, "picker mode")
        check(configuration.excludedWindowIDs.isEmpty && configuration.excludedBundleIDs.isEmpty, "no exclusions")
        check(!configuration.allowsChangingSelectedContent, "selection cannot change")

        // The async methods of CKDatabase are part of CloudKit.framework; the SDK here has no declaration for them.
        let cloudKit = dlopen("/System/Library/Frameworks/CloudKit.framework/CloudKit", RTLD_NOW)
        for symbol in ["$sSo10CKDatabaseC8CloudKitE5_saveySo8CKRecordCAFYaKF",
                       "$sSo10CKDatabaseC8CloudKitE5_saveySo14CKSubscriptionCAFYaKF",
                       "$sSo10CKDatabaseC8CloudKitE13_deleteRecord6withIDSo08CKRecordG0CAG_tYaKF"] {
            check(dlsym(cloudKit, symbol) != nil, "CloudKit exports \(symbol)")
        }

        let monitor = AppExtensionPoint.Monitor()
        check(monitor.identities.isEmpty, "no app extensions")

        exit(failures == 0 ? 0 : 1)
    }
}
