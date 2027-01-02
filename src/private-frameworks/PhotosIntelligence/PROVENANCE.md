# PhotosIntelligence

A private framework: Apple documents nothing of it. The names are those that Photos imports, also listed in the
SDK's `PhotosIntelligence.tbd`. No Apple binary was disassembled or listed, and no `.swiftinterface`, module map or
SDK header was read.

The `.tbd` lists seven more cases of `MemoryLaunchType` (`entryCard`, `feedCreateButton`, `internalCLI`,
`internalTesting`, `remixButton`, `shortcuts`, `watchNext`) and the members `intValue` and `prettyPrint`. They are
left out because Photos does not import them, so `init(rawValue:)` gives nil for those cases.

| Fact | Status |
|---|---|
| `MemoryLaunchType`, its three cases here, `init(rawValue: String)` and `rawValue` | from the imported names and the `.tbd` |
| The enum is not frozen | from the imported names (a symbol for each case) |
| The raw value of each case is its name | GUESS |
| `PNUserDefaultPhotosAppFinishedLaunching` is an `NSString *const` | GUESS, from its name: a user defaults key. The `.tbd` also exports `PNUserDefaultPhotosAppLastLaunchDateKey`, which fits a user defaults key |
| Its text is its name | GUESS |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS: Darling's default; the `.tbd` gives current version 821.0.120 and no compatibility version, which means 1.0.0, so a program linked against it accepts this library |
| 64-bit only | the targets of the `.tbd` |
