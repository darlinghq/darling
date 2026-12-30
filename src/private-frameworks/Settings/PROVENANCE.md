# Settings.framework provenance

There is no public documentation. The names are the 89 that applications import; they give every type and
signature. Behaviour was observed from outside, through those names and the Objective-C and Swift runtimes, on
macOS 26 (x86_64, hosted runners): `tests/src/settings_behaviour.swift` and `tests/src/settings_names.c` run
there against Apple's framework.

| Fact | Status |
|---|---|
| The five protocols are Objective-C protocols | measured |
| `SidebarItem`, `SidebarSection`, `NavigationToken`, `SettingsNavigationPath`, `SettingsSearchItem`, `TitlebarConfiguration`, `InitializationParameters`, `AEDescCodable` and the host view controller are `NSObject` subclasses; `Log`, `SettingsExtension` and `SettingsService` are Swift classes | measured |
| What `SidebarItem`, `SettingsSearchItem` and `AEDescCodable` keep; secure coding of `AEDescCodable` | measured |
| `AvailabilityType` is an integer enum with the values 0 to 3; 0 is "undetermined", 1 is "available" | measured |
| Names of the values 2 and 3 | unknown, left out |
| `SettingsAttributes` has ten cases; the four that no application imports are left out | measured |
| Text of `UIExtensionPointIdentifier` | measured |
| Members of the five protocols and of `_EXExtensionRepresenting` | unknown, declared empty |
| `_EXExtensionIdentity` adopts `_EXExtensionRepresenting` | measured; Darling's class does not adopt it yet |
| Identifier, name, bundle and attributes of a `SettingsExtension` | unknown how they are read: empty, `nil` |
| `SettingsService`, the host controller and views, `SettingsExtensionAccessoryView` | guess: no pane can be hosted, so every request answers "unavailable" at once |
| `NavigationToken.isEqualToTokenPath` compares identity | guess |
| `NSSecureCoding` of the other `NSObject` classes, `Identifiable` of `SidebarItem` and `SettingsExtension`, `View` of the accessory view | on macOS, missing here: no imported name |
| Log format of `Log.notice` | guess |
| Dylib versions `1.0.0` | guess |

`_EXExtensionRepresenting` is declared in `shims/SettingsShims.h`. It belongs in ExtensionFoundation.
