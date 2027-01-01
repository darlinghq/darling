# PhotosIntelligence

A private framework: Apple documents nothing of it. It has only the names that Photos imports. No Apple binary was
disassembled or listed, and no `.swiftinterface` or SDK header was read.

| Fact | Status |
|---|---|
| `MemoryLaunchType`, its cases, `init(rawValue: String)` and `rawValue` | from the imported names |
| The enum is not frozen | from the imported names (a symbol for each case) |
| The raw value of each case is its name | GUESS |
| `PNUserDefaultPhotosAppFinishedLaunching` is an `NSString *const` | GUESS, from its name: a user defaults key |
| Its text is its name | GUESS |
| Dylib versions `1.0.0`, 64-bit only | GUESS |
