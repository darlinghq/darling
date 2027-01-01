// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
import Darwin
import Foundation
import ToolKit
import WorkflowKit

private enum TestTxError: Error {
    case boom
}

@main
enum WorkflowKitAPITest {
    static func main() async {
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

        // 1. C constants & functions
        check(!WFAllowDeletingLargeAmountsOfDataKey.isEmpty, "WFAllowDeletingLargeAmountsOfDataKey")
        check(!WFAllowDeletingWithoutConfirmationKey.isEmpty, "WFAllowDeletingWithoutConfirmationKey")
        check(!WFAllowSharingLargeAmountsOfDataKey.isEmpty, "WFAllowSharingLargeAmountsOfDataKey")
        check(!WFChooseFromMenuListItemsKey.isEmpty, "WFChooseFromMenuListItemsKey")
        check(!WFCloudKitSyncEnabledKey.isEmpty, "WFCloudKitSyncEnabledKey")
        check(!WFLeakDetectionEnabledKey.isEmpty, "WFLeakDetectionEnabledKey")
        check(!WFRecentDocumentsKey.isEmpty, "WFRecentDocumentsKey")
        check(!WFRemoteQuarantineErrorDomain.isEmpty, "WFRemoteQuarantineErrorDomain")
        check(!WFScriptingActionEnabledKey.isEmpty, "WFScriptingActionEnabledKey")
        check(!WFShareShortcutEventSharingModeFileKnownContacts.isEmpty, "WFShareShortcutEventSharingModeFileKnownContacts")
        check(!WFShareShortcutEventSharingModeFilePublic.isEmpty, "WFShareShortcutEventSharingModeFilePublic")
        check(!WFShareShortcutEventSharingModeiCloudLink.isEmpty, "WFShareShortcutEventSharingModeiCloudLink")
        check(WFShortcutPackageFileFileExtension == "shortcut", "WFShortcutPackageFileFileExtension")
        check(!WFShortcutsAutomationsMergeEnabledKey.isEmpty, "WFShortcutsAutomationsMergeEnabledKey")
        check(!WFShortcutsPrivateSharingEnabledKey.isEmpty, "WFShortcutsPrivateSharingEnabledKey")
        check(!Notification.Name.WFStopShortcut.rawValue.isEmpty, "WFStopShortcutNotification")
        check(!WFSyncUnavailableMessageKey.isEmpty, "WFSyncUnavailableMessageKey")
        check(!WFUserDefaultsCloudKitDevEnvironmentKey.isEmpty, "WFUserDefaultsCloudKitDevEnvironmentKey")
        check(!WFUserDefaultsGalleryEnvironmentKey.isEmpty, "WFUserDefaultsGalleryEnvironmentKey")
        check(!WFUserDefaultsGalleryOverrideBuildKey.isEmpty, "WFUserDefaultsGalleryOverrideBuildKey")
        check(!WFUserDefaultsGalleryOverrideBuildVersionKey.isEmpty, "WFUserDefaultsGalleryOverrideBuildVersionKey")
        check(!WFUserDefaultsGallerySandboxKey.isEmpty, "WFUserDefaultsGallerySandboxKey")
        check(!WFWorkflowFileType.isEmpty, "WFWorkflowFileType")
        check(!WFWorkflowReferenceType.isEmpty, "WFWorkflowReferenceType")

        WFEnsureDaemonIsRunningForSyncIfNeeded()
        WFPresentInitializationErrorIfNecessary()
        WFPresentResumeSyncConfirmationAlertWithUserInterfaceIfNeeded()
        check(
            WFGallerySharingURLForIdentifier("abc123")?.absoluteString == "https://www.icloud.com/shortcuts/abc123",
            "WFGallerySharingURLForIdentifier valid"
        )
        check(
            WFGallerySharingURLForIdentifier("a/b?c#d")?.absoluteString == "https://www.icloud.com/shortcuts/a%2Fb%3Fc%23d",
            "WFGallerySharingURLForIdentifier percent-encodes reserved chars"
        )
        check(WFGallerySharingURLForIdentifier(".") == nil && WFGallerySharingURLForIdentifier("..") == nil, "WFGallerySharingURLForIdentifier rejects dot segments")
        check(WFGallerySharingURLForIdentifier("   ") == nil && WFGallerySharingURLForIdentifier(nil) == nil, "WFGallerySharingURLForIdentifier empty/nil")

        // 2. ObjC class hierarchy & instantiation
        let classNames = [
            "WFAction", "WFActionRegistry", "WFAddShortcutEvent", "WFArrayParameterState",
            "WFBundledActionProvider", "WFChooseFromMenuAction", "WFChooseFromMenuArrayParameterState",
            "WFCloudKitSyncSession", "WFConfiguredTrigger", "WFConfiguredTriggerRecord",
            "WFControlFlowAction", "WFDatabase", "WFFileStorageUtilities", "WFFilesystemTrigger",
            "WFGallerySessionManager", "WFHomeManager", "WFInitialization", "WFInterchangeManager",
            "WFMacHelper", "WFP2PSignedShortcutFileExporter", "WFParameterValueRegistry",
            "WFPropertyListParameterValue", "WFSecuredPreferences", "WFShareShortcutEvent",
            "WFShortcutExporter", "WFShortcutExtractor", "WFTriggerManager", "WFTriggerMetricsEmitter",
            "WFVariableString", "WFWorkflow", "WFWorkflowControllerState", "WFWorkflowCreationOptions",
            "WFWorkflowFile", "WFWorkflowFileDescriptor", "WFWorkflowPrepareForSharingOptions",
            "WFWorkflowRecord", "WFWorkflowReference", "WFiCloudShortcutFileExporter",
        ]
        for name in classNames {
            check(NSClassFromString(name) != nil, "ObjC class \(name) registered")
        }
        check(WFChooseFromMenuAction.isSubclass(of: WFControlFlowAction.self), "WFChooseFromMenuAction inherits WFControlFlowAction")
        check(WFControlFlowAction.isSubclass(of: WFAction.self), "WFControlFlowAction inherits WFAction")
        check(WFChooseFromMenuArrayParameterState.isSubclass(of: WFArrayParameterState.self), "WFChooseFromMenuArrayParameterState inherits WFArrayParameterState")
        check(WFFilesystemTrigger.isSubclass(of: WFConfiguredTrigger.self), "WFFilesystemTrigger inherits WFConfiguredTrigger")
        check(WFP2PSignedShortcutFileExporter.isSubclass(of: WFShortcutExporter.self), "WFP2PSignedShortcutFileExporter inherits WFShortcutExporter")
        check(WFiCloudShortcutFileExporter.isSubclass(of: WFShortcutExporter.self), "WFiCloudShortcutFileExporter inherits WFShortcutExporter")

        // 3. String.ifNotEmpty, WFContentCategory.symbolName, WFDatabase extensions (incl. unlock on throw)
        check("hello".ifNotEmpty == "hello" && "".ifNotEmpty == nil, "String.ifNotEmpty")
        check(WFContentCategory(rawValue: "Media").symbolName == "play.rectangle", "WFContentCategory.symbolName Media")
        check(!WFContentCategory(rawValue: "Custom").symbolName.isEmpty, "WFContentCategory.symbolName default")

        let db = WFDatabase()
        let txResult = try? db.performTransaction(reason: "unit-test") {
            try db.performTransaction(reason: "nested") { 42 }
        }
        check(txResult == 42, "WFDatabase.performTransaction reentrant")
        do {
            _ = try db.performTransaction(reason: "throwing") { throw TestTxError.boom }
            check(false, "performTransaction should rethrow")
        } catch {
            check((error as? TestTxError) == .boom, "performTransaction propagates error")
        }
        check((try? db.performTransaction(reason: "after-throw") { 7 }) == 7, "performTransaction unlocks after throw")
        check((try? db.recoverMissingShortcuts()) == 0, "WFDatabase.recoverMissingShortcuts")

        // 4. OrderedDictionary
        var od = OrderedDictionary<String, Int>()
        od["second"] = 2
        od["first"] = 1
        od["third"] = 3
        od["second"] = 20
        check(od.values == [20, 1, 3] && od.keys == ["second", "first", "third"], "OrderedDictionary order")
        od["first"] = nil
        check(od.values == [20, 3], "OrderedDictionary removal")

        // 5. DrawerAction, DrawerActionSection, ActionDrawerDataSource (ObservableObject, re-registration, diacritics)
        let descItem = DrawerAction.DescriptionItem(title: "Note", description: NSAttributedString(string: "Opens a URL"))
        var drawerAction = DrawerAction(
            id: "org.darling.actions.openurl",
            title: "Open URLs",
            isFavorite: false,
            needsInternalBadge: false,
            descriptionItems: [descItem]
        )
        let otherAction = DrawerAction(id: "org.darling.actions.other", title: "Other")
        check(drawerAction != otherAction, "DrawerAction inequality")
        drawerAction.isFavorite = true
        check(drawerAction.isFavorite && drawerAction.title == "Open URLs" && drawerAction.icon == nil, "DrawerAction properties + modify")
        check(drawerAction.descriptionItems.count == 1 && drawerAction.descriptionItems[0].title == "Note", "DrawerAction.DescriptionItem")
        if case .action(let inserted)? = drawerAction.itemForInserting(homeID: nil) {
            check(inserted.identifier == drawerAction.id, "DrawerAction.itemForInserting")
        } else {
            check(false, "DrawerAction.itemForInserting returned nil")
        }

        let ds = ActionDrawerDataSource()
        var changeCount = 0
        let cancellable = ds.objectWillChange.sink {
            // Query inside sink to confirm no lock-reentrancy deadlock.
            _ = ds.categories
            changeCount += 1
        }
        check(!ds.categories.isEmpty && !ds.showsAppleIntelligenceSection, "ActionDrawerDataSource defaults")
        check(ActionDrawerDataSource.shared !== ds, "ActionDrawerDataSource.shared")
        ds.register(action: drawerAction, category: WFContentCategory(rawValue: "Web"), appIdentifier: "com.example.web")
        ds.register(app: ContainerDefinition(containerId: "b", name: "Zeta"))
        ds.register(app: ContainerDefinition(containerId: "a", name: "Alpha"))
        ds.showsAppleIntelligenceSection = true
        check(changeCount >= 4 && ds.showsAppleIntelligenceSection, "ActionDrawerDataSource emits objectWillChange")

        // Re-registering same action ID updates canonical copy in category & app buckets without stale data.
        let updatedAction = DrawerAction(id: "org.darling.actions.openurl", title: "Open Café URL & URL", isFavorite: true)
        ds.register(action: updatedAction, category: WFContentCategory(rawValue: "Web"), appIdentifier: "com.example.web")
        check(ds.actions(in: WFContentCategory(rawValue: "Web")).first?.actions.first?.title == "Open Café URL & URL", "re-register updates category copy")
        check(ds.actions(for: "com.example.web").first?.actions.first?.title == "Open Café URL & URL", "re-register updates app copy")

        let sortedApps = ds.appsByName()
        check(sortedApps.map { $0.name } == ["Alpha", "Zeta"], "ActionDrawerDataSource.appsByName")

        let multiSearch = ds.searchResults(query: "url")
        check(multiSearch.actions.count == 1 && multiSearch.actions[0].titleMatchingRanges.count == 2, "searchResults finds multiple matches")
        let diacriticSearch = ds.searchResults(query: "cafe")
        check(diacriticSearch.actions.count == 1 && diacriticSearch.actions[0].titleMatchingRanges.count == 1, "searchResults matches diacritics")
        let combiningSearch = ds.searchResults(query: "\u{0301}")
        check(combiningSearch.actions.count <= 1, "searchResults combining-only query terminates cleanly")

        check(ds.actions(in: WFContentCategory(rawValue: "Web"), query: "open").first?.actions.count == 1, "actions(in:query:)")
        check(ds.allAppActions().count == 1, "allAppActions")
        check(ds.favorites(query: "open").first?.actions.count == 1, "favorites(query:)")

        let rawAction = WFAction()
        rawAction.identifier = "org.darling.actions.openurl"
        check(ds.action(for: rawAction) == updatedAction, "action(for:) resolves updated DrawerAction")
        cancellable.cancel()

        // 6. AggregatedEntry, AutoShortcutApp, AutoShortcutsAppsDataSource, WFShortcutSharingValidator
        let ref = WFWorkflowReference()
        ref.identifier = "wf-1"
        if case .userShortcut(let unwrappedRef) = AggregatedEntry.userShortcut(ref) {
            check(unwrappedRef.identifier == "wf-1", "AggregatedEntry.userShortcut")
        }
        check(AutoShortcutApp(localizedName: "Timer").localizedName == "Timer", "AutoShortcutApp")

        let autoDS = AutoShortcutsAppsDataSource(organizedCollections: true)
        check(autoDS.organizedCollections, "AutoShortcutsAppsDataSource.init")
        check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), "$s11WorkflowKit27AutoShortcutsAppsDataSourceC13getWFWorkflow3forSo0I0CSo23WFExecutableAppShortcutC_tYaKFTjTu") != nil, "dlsym getWFWorkflow async thunk")

        do {
            try WFShortcutSharingValidator.validateForExport(WFWorkflow())
            check(true, "WFShortcutSharingValidator.validateForExport")
        } catch {
            check(false, "WFShortcutSharingValidator threw unexpectedly: \(error)")
        }

        if failed == 0 {
            print("PASS: WorkflowKit (\(passed) checks)")
            exit(0)
        } else {
            print("FAILED: \(failed) of \(passed + failed) checks")
            exit(1)
        }
    }
}
