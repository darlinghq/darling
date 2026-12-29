# VoiceShortcutClient.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52064977716](https://github.com/cristim/darling/actions/runs/52064977716),
[run 52065080537](https://github.com/cristim/darling/actions/runs/52065080537),
[run 52065236492](https://github.com/cristim/darling/actions/runs/52065236492),
[run 52065744552](https://github.com/cristim/darling/actions/runs/52065744552).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Protocols | most of these classes conform to `NSSecureCoding` or `NSCopying` on macOS, [run 52064977716](https://github.com/cristim/darling/actions/runs/52064977716). The stubs do not, because they have no contents to copy |
| Texts of the constants | guessed; macOS told their lengths and that the guesses are equal, [run 52065080537](https://github.com/cristim/darling/actions/runs/52065080537). `WFWorkflowRunSourceKeyboardShortcut` was guessed in a second round, after its length was known, [run 52065236492](https://github.com/cristim/darling/actions/runs/52065236492). Those of the logs are C strings |
| `WFWorkflowIconDrawerAutomaticDimension` | its value 0 was read with `dlsym`, [run 52064977716](https://github.com/cristim/darling/actions/runs/52064977716). The type is a guess |
| `getWFGeneralLogObject` | measured: always the same log, [run 52064977716](https://github.com/cristim/darling/actions/runs/52064977716). Its subsystem and category are guesses |
| `VCIsInternalBuild` | measured: NO, [run 52064977716](https://github.com/cristim/darling/actions/runs/52064977716) |
| `WFWorkflowIconDrawerGloballyCacheDrawerContext` | it only returned, [run 52064977716](https://github.com/cristim/darling/actions/runs/52064977716). The argument is a guess, and it does nothing here |
| `ShortcutsFeatureFlags` enum (`macAutomations`, `macShowShareForNewBlankAutomations`, `isFeatureEnabled`) | names from imported Swift symbols; `isFeatureEnabled` delegates to `_os_feature_enabled_impl` with domain `"Shortcuts"` and the case name (guess) |
| `WFLog` static subscript `(_ category: WFLogCategoryName) -> os.Logger` | signature from imported Swift symbol; `WFLogCategoryName` is `const char *` matching the measured C-string `WFLogCategory*` constants; returns `os.Logger(subsystem: WFLogSubsystem, category:)` |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
