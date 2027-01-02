# TeaUI provenance

A private framework of macOS for Mac Catalyst applications. No public documentation is known.

## Known

The names that applications import, with their mangled Swift signatures (166 of 182 exact mangled names matched, plus 2 `UIFont` extensions awaiting `UIFontDescriptorSymbolicTraits` `NS_OPTIONS` in AppKit):
- `DebugDataSource` (open root class with `init()` and `add(_:_:)`, built with library evolution), `DebugModel`, `DebugBundle`, `DebugWindow`, `DebugWindowDelegate`, `DebugNavigationController`, `DebugItem`.
- `TeaSettings.Settings` extensions (`Blueprint.Impressions.scrollDelta`, `Container.TestSuite`, `Container.testSuite`) and `UISettingProperty` (when `SwiftUI` is built).
- Container, scene, and lifecycle types: `ContainerScope`, `ContainerManager`, `ContainerEnviromentProvider`, `FrameworkAssembly`, `SceneProviderType`, `SceneProvider`, `WindowScene`, `SceneDelegate`, `AppMonitor`, `Bootstrapper`, `AppBackgroundTaskManager`, `StateRestorationActivityProvider`, `StateRestoreController`.
- Commands, menu, keyboard, and radar types: `Command`, `Commands`, `CommandTracker`, `CommandContextProvider`, `CommandExecutionLocation`, `CommandExecutionSource`, `CommandHandlerType`, `CommandCenterType`, `MenuManagerType`, `KeyboardInputMonitorType`, `RadarComponent`, `RadarAttachment`, `RadarDiagnostics`, `Radar`, `RadarAttachmentResolverType`, `RadarCommandHandler`.
- Navigation, handlers, and utility types: `Navigator`, `AnyNavigator`, `StackNavigator`, `AppURLContext`, `URLHandlerRoute`, `ShortcutItemHandlerMatch`, `ShortcutItemHandlerPattern`, `ShortcutItemHandlerType`, `ShortcutItemHandlerManager`, `UserActivityHandlerManager`, `CardViewPresentationState`, `Debounce`, `JSONText`, `JSONTextViewController`.
- UIKit, CoreGraphics, and Foundation extensions (`UITableView`, `UIRectCorner`, `UIViewController`, `NSNotification.Name`, `UIInterfaceOrientation`, `CGRect`, `UIFont`, `UIColor`, `UIDevice`, `UIWindow`).
- Objective-C stub classes `TSAppMonitor`, `TUAssembly`, `TUKeyboardInputMonitor`, `TUWindowRestorationManager`, and constant `TUDidFinishRestoringWindowsNotification`.

No Apple binary, SDK header, or interface file was used.

## Guesses

- All behavioral implementations beyond imported Swift signatures are inferred from the type/method names and marked `GUESS` in source.
- `DebugDataSource` keeps entries in insertion order in private `_entries`; no menu displays them.
- `ContainerManager` reuses one container for `.application` and creates a fresh container sharing `singletonPool` for `.scene`.
- `Bootstrapper` drains `afterBootstrap(on:run:)` callbacks when `startBootstrapping` runs and updates `window.frame.size` when a positive `defaultWindowSize` is given.
- `ShortcutItemHandlerManager` dispatches to the first registered handler whose pattern predicate matches (`nil` matches all).
- `UISettingProperty` reads via `TeaSettings.SettingReader.shared` and writes via `TeaSettings.Updatable`.
- The four Objective-C stub classes have unknown methods and log unknown selectors via `DARLING_STUB_CLASS`.
- `TUDidFinishRestoringWindowsNotification` uses its symbol name as its value.

## Missing

14 imported names are missing. They use these types of `TeaFoundation`: `URLHandlerManager`, `SceneConnectionOptions` and `JSON`, which exist by now, and `StateMachineEvent`/`StateMachineState` and cases of `ApplicationStateLaunchOptionKey`.
