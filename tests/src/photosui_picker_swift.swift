// SPDX-License-Identifier: GPL-3.0-only
// The Swift API of the macOS photo picker. Passes on macOS 26.
import AppKit
import PhotosUI

final class Receiver: PHPickerViewControllerDelegate {
    func picker(_ picker: PHPickerViewController, didFinishPicking results: [PHPickerResult]) {}
}

@main
struct Test {
    static var failures = 0

    static func check(_ passed: Bool, _ what: String) {
        print("\(passed ? "ok" : "FAIL"): \(what)")
        failures += passed ? 0 : 1
    }

    @MainActor static func main() {
        var configuration = PHPickerConfiguration()
        check(configuration.selectionLimit == 1 && configuration.filter == nil, "defaults")
        check(configuration.preferredAssetRepresentationMode == .automatic, "default representation")
        configuration.selectionLimit = 3
        configuration.filter = .any(of: [.images, .not(.screenshots)])
        configuration.preferredAssetRepresentationMode = .current
        check(configuration.filter == .any(of: [.images, .not(.screenshots)]), "equal filters")
        check(PHPickerFilter.images != .videos, "different filters")

        var changed = configuration
        changed.selectionLimit = 5
        check(configuration.selectionLimit == 3, "a configuration is a value")

        let update = PHPickerConfiguration.Update()
        check(update.selectionLimit == nil && update.edgesWithoutContentMargins == nil, "an update starts empty")

        _ = NSApplication.shared
        let picker = PHPickerViewController(configuration: configuration)
        check(picker.configuration.selectionLimit == 3, "configuration of the picker")
        check(picker.configuration.preferredAssetRepresentationMode == .current, "representation of the picker")
        changed = picker.configuration
        changed.selectionLimit = 5
        check(picker.configuration.selectionLimit == 3, "the picker keeps its configuration")
        picker.updatePicker(using: update)
        check(picker.configuration.selectionLimit == 3, "an empty update")

        var receiver: Receiver? = Receiver()
        picker.delegate = receiver
        check(picker.delegate === receiver, "delegate")
        weak var released = receiver
        receiver = nil
        check(released == nil, "the delegate is not retained")

        print(failures == 0 ? "PASS" : "FAIL")
        exit(failures == 0 ? 0 : 1)
    }
}
