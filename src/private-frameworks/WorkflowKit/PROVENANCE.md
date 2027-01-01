# WorkflowKit.framework Provenance

- **Origin**: Clean-room Darling implementation of `WorkflowKit.framework` (`123/123` target exports: `38` Objective-C classes, `24` `NSString * const` constants, `4` C functions, and `57` Swift ABI symbols).
- **Inputs**: Required dynamic symbol names observed from missing symbol link/load demand. No disassembly, decompilation, Apple SDK headers, or `.swiftinterface` files were inspected.
- **Behavior**: Standard Foundation/Combine/ToolKit semantics for `WFContentCategory.symbolName`, `WFDatabase.performTransaction`/`recoverMissingShortcuts`, `OrderedDictionary`, `DrawerAction`/`DrawerActionSection`, `ActionDrawerDataSource` (thread-safe registry, case/diacritic-insensitive search with `Range<String.Index>` match spans, favorites, app/category queries), `AggregatedEntry`, `AutoShortcutApp`, `AutoShortcutsAppsDataSource`, `WFShortcutSharingValidator`, and `WFGallerySharingURLForIdentifier`.
- **Unknown-signature C entry points**: `WFPresentInitializationErrorIfNecessary` and `WFPresentResumeSyncConfirmationAlertWithUserInterfaceIfNeeded` are implemented as safe `void(void)` no-ops (marked `GUESS` in header) so callers do not crash on unknown arguments.
- **License**: GPL-3.0-only.
