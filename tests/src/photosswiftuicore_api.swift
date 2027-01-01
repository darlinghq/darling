// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Darwin
import Foundation
import PhotosSwiftUICore
import PhotosSwiftUICoreShims
import PhotosUIFoundation
import PhotosUIFoundationShims
import SwiftUI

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

private final class TestFastEnumeration: NSObject, PXFastEnumeration {
    let storage: NSArray
    init(_ items: [Any]) {
        self.storage = items as NSArray
    }
    func countByEnumerating(
        with state: UnsafeMutablePointer<NSFastEnumerationState>,
        objects buffer: AutoreleasingUnsafeMutablePointer<AnyObject?>,
        count len: Int
    ) -> Int {
        storage.countByEnumerating(with: state, objects: buffer, count: len)
    }
}

private final class TestMenuElement: NSObject, PXMenuElement {
    let label: String
    init(_ label: String) {
        self.label = label
    }
}

private final class TestSelectionDelegate: PhotosSelectionDelegate {
    var changeCount = 0
    func photosSelectionDidChange(_ selection: any PhotosSelection) {
        changeCount += 1
    }
}

private final class TestActionManagerDelegate: PhotosActionManagerDelegate {
    var actions: [String] = []

    func performAction(
        type: PXActionType,
        items: any PXFastEnumeration,
        actionManager: PhotosActionManager
    ) {
        actions.append("action:\(type.rawValue)")
    }

    func performActionForMerging(
        containerObject: AnyObject?,
        sourceObjects: any PXFastEnumeration,
        targetObject: AnyObject?
    ) {
        actions.append("merge:\(containerObject != nil):\(targetObject != nil)")
    }

    func performActionForReordering(
        containerObject: AnyObject?,
        sourceObjects: any PXFastEnumeration,
        targetObject: AnyObject?
    ) {
        actions.append("reorder")
    }

    func performActionForAdding(
        items: any PXFastEnumeration,
        target: AnyObject,
        actionManager: PhotosActionManager
    ) {
        actions.append("add")
    }

    func actionMenuElements(
        forItems: [AnyObject],
        actionManager: PhotosActionManager,
        allowedActionTypes: Set<String>?
    ) -> [any PXMenuElement] {
        let count = forItems.count
        let allowed = allowedActionTypes?.count ?? 0
        return [TestMenuElement("items:\(count):allowed:\(allowed)")]
    }
}

private final class TestExportDelegate: PhotosExportManagerDelegate {
    var configuredCount = 0
    func configure(itemProvider: NSItemProvider, forExporting: AnyObject) {
        configuredCount += 1
        itemProvider.suggestedName = "export-\(configuredCount)"
    }
}

private final class TestSnapshotDelegate: PhotosSnapshotProviderDelegate {
    var lastFrame: CGRect = .zero
    func snapshotImage(for item: PhotosSelectionLayoutItem) -> Image {
        lastFrame = item.globalFrame
        return Image(systemName: "photo")
    }
}

private final class TestSummaryDelegate: PhotosSummaryDelegate {
    var notifications = 0
    var lastTitle: String?
    func photosSummaryDidChange(_ summary: PhotosSummary) {
        notifications += 1
        lastTitle = summary.title
    }
}

private struct UniqueAddressHolder {
    @UniqueAddress var tokenA: UnsafeRawPointer
    @UniqueAddress var tokenB: UnsafeRawPointer
}

@main
struct PhotosSwiftUICoreAPITest {
    static func main() {
        // 1. PhotosUIFoundation Swift APIs
        let addr1 = UniqueAddress()
        let addr2 = UniqueAddress()
        let addr1Copy = addr1
        check(addr1.wrappedValue != addr2.wrappedValue, "UniqueAddress distinct addresses")
        check(addr1.wrappedValue == addr1Copy.wrappedValue, "UniqueAddress copy shares address")
        let holder = UniqueAddressHolder()
        check(holder.tokenA != holder.tokenB, "UniqueAddress property wrapper distinct addresses")

        let nullPath = PXSimpleIndexPath.null
        check(
            nullPath.dataSourceIdentifier == 0
                && nullPath.section == NSNotFound
                && nullPath.item == NSNotFound
                && nullPath.subitem == NSNotFound,
            "PXSimpleIndexPath.null matches PXSimpleIndexPathNull"
        )

        // 2. LemonadePhotosSelection & PhotosSelection protocol
        let selection = LemonadePhotosSelection()
        let selDelegate = TestSelectionDelegate()
        selection.photosSelectionDelegate = selDelegate
        check(selection.photosSelectionDelegate === selDelegate, "LemonadePhotosSelection delegate set")
        selection.notifySelectionChanged()
        check(selDelegate.changeCount == 1, "LemonadePhotosSelection notifies delegate")
        let asProtocol: any PhotosSelection = selection
        check(asProtocol.photosSelectionDelegate === selDelegate, "LemonadePhotosSelection conforms to PhotosSelection")
        do {
            let scopedSel = LemonadePhotosSelection()
            do {
                let ephemeral = TestSelectionDelegate()
                scopedSel.photosSelectionDelegate = ephemeral
                check(scopedSel.photosSelectionDelegate === ephemeral, "LemonadePhotosSelection weak delegate assigned")
            }
            check(scopedSel.photosSelectionDelegate == nil, "LemonadePhotosSelection delegate is weak")
        }

        // 3. PhotosSelectionCoordinator
        let coordinator = PhotosSelectionCoordinator()
        let obj1: any NSObjectProtocol & NSCopying = "asset-1" as NSString
        let obj2: any NSObjectProtocol & NSCopying = "asset-2" as NSString
        coordinator.availableObjects = [obj1, obj2]
        check(coordinator.selectedObjects.isEmpty, "PhotosSelectionCoordinator starts empty")
        coordinator.selectAll()
        check(coordinator.selectedObjects.count == 2, "PhotosSelectionCoordinator.selectAll selects all")
        coordinator.deselectAll()
        check(coordinator.selectedObjects.isEmpty, "PhotosSelectionCoordinator.deselectAll clears")

        // 4. PhotosSelectionLayoutItem
        let layoutItem = PhotosSelectionLayoutItem(
            globalFrame: CGRect(x: 10, y: 20, width: 100, height: 80),
            cornerRadius: 12.5
        )
        check(layoutItem.globalFrame.width == 100 && layoutItem.globalFrame.height == 80, "PhotosSelectionLayoutItem.globalFrame")
        check(layoutItem.cornerRadius == 12.5, "PhotosSelectionLayoutItem.cornerRadius")

        // 5. PhotosActionManager & Delegate
        let actionDelegate = TestActionManagerDelegate()
        let actionManager = PhotosActionManager(delegate: actionDelegate)
        check(actionManager.delegate === actionDelegate, "PhotosActionManager init(delegate:)")
        actionManager.delegate = nil
        check(actionManager.delegate == nil, "PhotosActionManager delegate setter nil")
        actionManager.delegate = actionDelegate
        let items = TestFastEnumeration(["a" as NSString])
        let actionType = PXActionType(rawValue: "PXActionTypeEdit")
        actionDelegate.performAction(type: actionType, items: items, actionManager: actionManager)
        actionDelegate.performActionForMerging(containerObject: NSObject(), sourceObjects: items, targetObject: nil)
        actionDelegate.performActionForReordering(containerObject: nil, sourceObjects: items, targetObject: nil)
        actionDelegate.performActionForAdding(items: items, target: NSObject(), actionManager: actionManager)
        let menus = actionDelegate.actionMenuElements(
            forItems: [NSObject(), NSObject()],
            actionManager: actionManager,
            allowedActionTypes: ["edit", "delete"]
        )
        check(actionDelegate.actions == ["action:PXActionTypeEdit", "merge:true:false", "reorder", "add"], "PhotosActionManagerDelegate actions")
        check(menus.count == 1 && (menus[0] as? TestMenuElement)?.label == "items:2:allowed:2", "PhotosActionManagerDelegate menu elements")
        do {
            let scopedAction = PhotosActionManager()
            do {
                let ephemeral = TestActionManagerDelegate()
                scopedAction.delegate = ephemeral
                check(scopedAction.delegate === ephemeral, "PhotosActionManager weak delegate assigned")
            }
            check(scopedAction.delegate == nil, "PhotosActionManager delegate is weak")
        }

        // 6. PhotosExportManager & Delegate
        let exportDelegate = TestExportDelegate()
        let exportManager = PhotosExportManager(delegate: exportDelegate)
        check(exportManager.delegate === exportDelegate, "PhotosExportManager init(delegate:)")
        let provider = NSItemProvider()
        exportManager.delegate?.configure(itemProvider: provider, forExporting: NSObject())
        check(exportDelegate.configuredCount == 1 && provider.suggestedName == "export-1", "PhotosExportManagerDelegate configure")
        exportManager.delegate = nil
        check(exportManager.delegate == nil, "PhotosExportManager delegate setter")
        do {
            let scopedExport = PhotosExportManager()
            do {
                let ephemeral = TestExportDelegate()
                scopedExport.delegate = ephemeral
                check(scopedExport.delegate === ephemeral, "PhotosExportManager weak delegate assigned")
            }
            check(scopedExport.delegate == nil, "PhotosExportManager delegate is weak")
        }

        // 7. PhotosSnapshotProvider & Delegate
        let snapProvider = PhotosSnapshotProvider()
        let snapDelegate = TestSnapshotDelegate()
        snapProvider.delegate = snapDelegate
        _ = snapProvider.delegate?.snapshotImage(for: layoutItem)
        check(snapDelegate.lastFrame == layoutItem.globalFrame, "PhotosSnapshotProviderDelegate snapshotImage")
        do {
            let scopedSnap = PhotosSnapshotProvider()
            do {
                let ephemeral = TestSnapshotDelegate()
                scopedSnap.delegate = ephemeral
                check(scopedSnap.delegate === ephemeral, "PhotosSnapshotProvider weak delegate assigned")
            }
            check(scopedSnap.delegate == nil, "PhotosSnapshotProvider delegate is weak")
        }

        // 8. PhotosSummary & Delegate
        let summary = PhotosSummary()
        let summaryDelegate = TestSummaryDelegate()
        summary.delegate = summaryDelegate
        check(summary.title == nil && summary.subtitle == nil && !summary.isHidden, "PhotosSummary defaults")
        summary.title = "10 Photos"
        summary.title = "10 Photos"
        summary.subtitle = "Yesterday"
        summary.subtitle = "Yesterday"
        summary.isHidden = true
        summary.isHidden = true
        check(summary.title == "10 Photos" && summary.subtitle == "Yesterday" && summary.isHidden, "PhotosSummary properties")
        check(summaryDelegate.notifications == 3 && summaryDelegate.lastTitle == "10 Photos", "PhotosSummary notifies on change only")
        summary.title = nil
        summary.subtitle = nil
        check(summary.title == nil && summary.subtitle == nil && summaryDelegate.notifications == 5, "PhotosSummary notifies on nil reset")
        do {
            let scopedSummary = PhotosSummary()
            do {
                let ephemeral = TestSummaryDelegate()
                scopedSummary.delegate = ephemeral
                check(scopedSummary.delegate === ephemeral, "PhotosSummary weak delegate assigned")
            }
            check(scopedSummary.delegate == nil, "PhotosSummary delegate is weak")
        }

        // 9. PhotosToolbarContainer & PreferenceKey
        let toolbar1 = PhotosToolbarContainer { Text("Done") }
        let toolbar1Copy = toolbar1
        let toolbar2 = PhotosToolbarContainer { Text("Cancel") }
        check(toolbar1 == toolbar1Copy && toolbar1 != toolbar2, "PhotosToolbarContainer Equatable")
        var prefToolbar: PhotosToolbarContainer? = PhotosToolbarContentPreferenceKey.defaultValue
        check(prefToolbar == nil, "PhotosToolbarContentPreferenceKey defaultValue nil")
        PhotosToolbarContentPreferenceKey.reduce(value: &prefToolbar) { toolbar1 }
        check(prefToolbar == toolbar1, "PhotosToolbarContentPreferenceKey reduce updates")
        PhotosToolbarContentPreferenceKey.reduce(value: &prefToolbar) { nil }
        check(prefToolbar == toolbar1, "PhotosToolbarContentPreferenceKey reduce ignores nil")

        // 10. PhotosSectionPickerContext & PreferenceKey
        let itemAll = PhotosSectionPickerContext.Item(localizedString: "All Photos")
        let itemFav = PhotosSectionPickerContext.Item(localizedString: "Favorites")
        let itemIdA = PhotosSectionPickerContext.Item(id: "sec-a", localizedString: "All Photos")
        let itemIdB = PhotosSectionPickerContext.Item(id: "sec-b", localizedString: "All Photos")
        check(itemAll == PhotosSectionPickerContext.Item(localizedString: "All Photos") && itemAll != itemFav, "PhotosSectionPickerContext.Item Equatable")
        check(itemIdA.id == "sec-a" && itemIdA != itemIdB, "PhotosSectionPickerContext.Item explicit id")
        check(itemAll.localizedString == "All Photos", "PhotosSectionPickerContext.Item.localizedString")
        var currentItem = itemAll
        let binding = Binding(get: { currentItem }, set: { currentItem = $0 })
        let pickerCtx = PhotosSectionPickerContext(selectedItem: binding, items: [itemAll, itemFav])
        check(pickerCtx.items.count == 2 && pickerCtx.selectedItem.wrappedValue == itemAll, "PhotosSectionPickerContext getters")
        pickerCtx.selectedItem.wrappedValue = itemFav
        check(currentItem == itemFav, "PhotosSectionPickerContext.selectedItem binding writes through")
        var prefPicker: PhotosSectionPickerContext? = PhotosSectionPickerPreferenceKey.defaultValue
        check(prefPicker == nil, "PhotosSectionPickerPreferenceKey defaultValue nil")
        PhotosSectionPickerPreferenceKey.reduce(value: &prefPicker) { pickerCtx }
        check(prefPicker?.items.count == 2, "PhotosSectionPickerPreferenceKey reduce")
        PhotosSectionPickerPreferenceKey.reduce(value: &prefPicker) { nil }
        check(prefPicker?.items.count == 2, "PhotosSectionPickerPreferenceKey reduce ignores nil")

        // 11. PhotosCollectionSearchResultItemType
        let typeSet: Set<PhotosCollectionSearchResultItemType> = [.asset, .collection, .memory, .asset]
        check(typeSet.count == 3 && typeSet.contains(.memory), "PhotosCollectionSearchResultItemType Hashable")

        // 12. SwiftUI.EnvironmentValues extensions (all 6 get + set + stable defaults)
        var env = EnvironmentValues()
        check(env.photosSnapshotProvider == nil, "EnvironmentValues.photosSnapshotProvider default nil")
        check(env.photosSummary === env.photosSummary && !env.photosSummary.isHidden, "EnvironmentValues.photosSummary stable default")
        check(env.photosSelection === env.photosSelection, "EnvironmentValues.photosSelection stable default")
        check(env.photosActionManager === env.photosActionManager, "EnvironmentValues.photosActionManager stable default")
        check(env.photosExportManager === env.photosExportManager, "EnvironmentValues.photosExportManager stable default")
        check(env.photosSelectionCoordinator === env.photosSelectionCoordinator && env.photosSelectionCoordinator.selectedObjects.isEmpty, "EnvironmentValues.photosSelectionCoordinator stable default")

        env.photosSummary = summary
        env.photosSelection = selection
        env.photosActionManager = actionManager
        env.photosExportManager = exportManager
        env.photosSnapshotProvider = snapProvider
        env.photosSelectionCoordinator = coordinator

        check(env.photosSummary === summary, "EnvironmentValues.photosSummary round-trip")
        check(env.photosSelection === selection, "EnvironmentValues.photosSelection round-trip")
        check(env.photosActionManager === actionManager, "EnvironmentValues.photosActionManager round-trip")
        check(env.photosExportManager === exportManager, "EnvironmentValues.photosExportManager round-trip")
        check(env.photosSnapshotProvider === snapProvider, "EnvironmentValues.photosSnapshotProvider round-trip")
        check(env.photosSelectionCoordinator === coordinator, "EnvironmentValues.photosSelectionCoordinator round-trip")

        if failed == 0 {
            print("PASS: PhotosSwiftUICore (\(passed) checks)")
            exit(0)
        } else {
            print("FAILED: \(failed) of \(passed + failed) checks")
            exit(1)
        }
    }
}
