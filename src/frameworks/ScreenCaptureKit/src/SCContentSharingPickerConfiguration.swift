// Copyright (C) 2026 Lubos Dolezel
//
// SCContentSharingPickerConfiguration as the value type of the Swift interface, over the Objective-C class. A new value
// allows the single window mode only and no change of the selection (observed on macOS 26.7.3).

@_exported import ScreenCaptureKit // Clang module
import Foundation

@available(macOS 14.0, *)
public struct SCContentSharingPickerConfiguration {
    public var allowedPickerModes: SCContentSharingPickerMode
    public var excludedWindowIDs: [Int]
    public var excludedBundleIDs: [String]
    public var allowsChangingSelectedContent: Bool

    public init() {
        allowedPickerModes = .singleWindow
        excludedWindowIDs = []
        excludedBundleIDs = []
        allowsChangingSelectedContent = false
    }

    init(_ object: __SCContentSharingPickerConfiguration) {
        allowedPickerModes = object.allowedPickerModes
        excludedWindowIDs = (object.excludedWindowIDs ?? []).map { Int($0.intValue) }
        excludedBundleIDs = object.excludedBundleIDs ?? []
        allowsChangingSelectedContent = object.allowsChangingSelectedContent
    }

    var object: __SCContentSharingPickerConfiguration {
        let object = __SCContentSharingPickerConfiguration()
        object.allowedPickerModes = allowedPickerModes
        object.excludedWindowIDs = excludedWindowIDs.map { NSNumber(value: $0) }
        object.excludedBundleIDs = excludedBundleIDs
        object.allowsChangingSelectedContent = allowsChangingSelectedContent
        return object
    }
}

@available(macOS 14.0, *)
extension SCContentSharingPicker {
    public var defaultConfiguration: SCContentSharingPickerConfiguration {
        get { SCContentSharingPickerConfiguration(__defaultConfiguration) }
        set { __defaultConfiguration = newValue.object }
    }
}
