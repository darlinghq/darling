// Copyright (C) 2026 Darling Developers
//
// Tests Mac Catalyst (iOSSupport) PhotosUI.framework Swift and Objective-C additions
// (PHPickerUpdateConfiguration, PHPickerConfiguration.Update,
// PHPickerViewController.updatePicker(using:), PHPickerResult._preferredContentsRect(targetSize:)).

import CoreGraphics
import Darwin
import Foundation
@_spi(DarlingTesting) import PhotosUI

setbuf(stdout, nil)

func runTests() -> Int {
    var failures = 0
    func check(_ condition: Bool, _ what: String) {
        print(condition ? "PASS" : "FAIL", what)
        if !condition { failures += 1 }
    }

    let symbols = [
        "$s8PhotosUI14PHPickerResultV22_preferredContentsRect10targetSizeSo6CGRectVSo6CGSizeV_tF",
        "$s8PhotosUI21PHPickerConfigurationV6UpdateV14selectionLimitSiSgvs",
        "$s8PhotosUI21PHPickerConfigurationV6UpdateVAEycfC",
        "$s8PhotosUI21PHPickerConfigurationV6UpdateVMa",
        "$sSo22PHPickerViewControllerC8PhotosUIE12updatePicker5usingyAC0A13ConfigurationV6UpdateV_tF",
        "OBJC_CLASS_$_PHPickerUpdateConfiguration",
    ]
    for sym in symbols {
        check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
    }

    // 1. Objective-C __PHPickerUpdateConfiguration defaults, NSCopying, NSSecureCoding
    let objcUpdate = __PHPickerUpdateConfiguration()
    check(objcUpdate.selectionLimit == 1, "__PHPickerUpdateConfiguration defaults selectionLimit to 1")
    check(objcUpdate.edgesWithoutContentMargins == .all, "__PHPickerUpdateConfiguration defaults edgesWithoutContentMargins to .all")
    objcUpdate.selectionLimit = 4
    objcUpdate.edgesWithoutContentMargins = [.leading, .trailing]
    let copiedUpdate = objcUpdate.copy() as? __PHPickerUpdateConfiguration
    check(copiedUpdate != nil && copiedUpdate !== objcUpdate, "__PHPickerUpdateConfiguration copy returns distinct instance")
    check(copiedUpdate?.selectionLimit == 4 && copiedUpdate?.edgesWithoutContentMargins == [.leading, .trailing], "__PHPickerUpdateConfiguration copy preserves fields")
    check(__PHPickerUpdateConfiguration.supportsSecureCoding, "__PHPickerUpdateConfiguration supportsSecureCoding")
    do {
        let archived = try NSKeyedArchiver.archivedData(withRootObject: objcUpdate, requiringSecureCoding: true)
        let decoded = try NSKeyedUnarchiver.unarchivedObject(ofClass: __PHPickerUpdateConfiguration.self, from: archived)
        check(decoded?.selectionLimit == 4 && decoded?.edgesWithoutContentMargins == [.leading, .trailing], "__PHPickerUpdateConfiguration NSSecureCoding round-trip preserves fields")
    } catch {
        check(false, "__PHPickerUpdateConfiguration NSSecureCoding threw: \(error)")
    }

    // 2. PHPickerConfiguration.Update defaults, setters, Equatable, Hashable, [] vs nil
    var updateA = PHPickerConfiguration.Update()
    var updateB = PHPickerConfiguration.Update()
    check(updateA.selectionLimit == nil && updateA.edgesWithoutContentMargins == nil, "Update starts with nil fields")
    check(updateA == updateB && updateA.hashValue == updateB.hashValue, "empty Updates are equal and hash equally")

    updateA.edgesWithoutContentMargins = []
    check(updateA.edgesWithoutContentMargins == [], "Update stores empty OptionSet []")
    check(updateA != updateB, "Update distinguishes edgesWithoutContentMargins=[] from nil")

    updateA.selectionLimit = 5
    updateA.edgesWithoutContentMargins = [.top, .bottom]
    check(updateA.selectionLimit == 5, "Update stores selectionLimit")
    check(updateA.edgesWithoutContentMargins == [.top, .bottom], "Update stores edgesWithoutContentMargins")
    check(updateA != updateB, "modified Update differs from empty Update")

    updateB.selectionLimit = 5
    updateB.edgesWithoutContentMargins = [.top, .bottom]
    check(updateA == updateB && updateA.hashValue == updateB.hashValue, "matching Updates are equal and hash equally")

    updateA.edgesWithoutContentMargins = nil
    check(updateA.edgesWithoutContentMargins == nil, "Update clears edgesWithoutContentMargins to nil")

    // 3. PHPickerViewController.updatePicker(using:) keeps original configuration unchanged
    var cfg = PHPickerConfiguration()
    cfg.selectionLimit = 3
    let picker = PHPickerViewController(configuration: cfg)
    check(picker.configuration.selectionLimit == 3, "picker preserves initial selectionLimit")

    picker.updatePicker(using: PHPickerConfiguration.Update())
    check(picker.configuration.selectionLimit == 3, "empty update leaves configuration unchanged")

    var edgesOnlyUpdate = PHPickerConfiguration.Update()
    edgesOnlyUpdate.edgesWithoutContentMargins = [.top]
    picker.updatePicker(using: edgesOnlyUpdate)
    check(picker.configuration.selectionLimit == 3, "edges-only update leaves configuration unchanged")

    var zeroLimitUpdate = PHPickerConfiguration.Update()
    zeroLimitUpdate.selectionLimit = 0
    picker.updatePicker(using: zeroLimitUpdate)
    check(picker.configuration.selectionLimit == 3, "selectionLimit=0 update accepted and leaves configuration snapshot unchanged")

    var nonEmptyUpdate = PHPickerConfiguration.Update()
    nonEmptyUpdate.selectionLimit = 7
    picker.updatePicker(using: nonEmptyUpdate)
    check(picker.configuration.selectionLimit == 3, "non-empty update leaves configuration snapshot unchanged")

    // 4. PHPickerResult._preferredContentsRect(targetSize:) and nonnull itemProvider invariant
    let provider = NSItemProvider()
    let result = PHPickerResult._makeTestingResult(itemProvider: provider, assetIdentifier: "asset-1")
    check(result.itemProvider === provider && result.assetIdentifier == "asset-1", "PHPickerResult preserves nonnull itemProvider and assetIdentifier")
    let rect1 = result._preferredContentsRect(targetSize: CGSize(width: 200, height: 100))
    let rect2 = result._preferredContentsRect(targetSize: .zero)
    let unit = CGRect(x: 0, y: 0, width: 1, height: 1)
    check(rect1 == unit, "_preferredContentsRect returns unit rect for positive targetSize")
    check(rect2 == unit, "_preferredContentsRect returns unit rect for zero targetSize")

    return failures
}

let failures = runTests()
print(failures == 0 ? "PASS all" : "FAIL \(failures)")
exit(failures == 0 ? 0 : 1)
