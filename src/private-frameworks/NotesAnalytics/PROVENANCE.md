# NotesAnalytics.framework provenance

New code with only the names that Notes imports from NotesAnalytics. It records no usage data and sends nothing.

| Fact | Source |
|---|---|
| Framework name, the 12 exported names | Notes' import list |
| `ICNAController`, `ICNAEventReporter`, `ICNAOptedInObject`, `ICNASnapshotBackgroundTask`, `ICNASnapshotReporter` are classes | the import list |
| Superclass `NSObject` of each class | inferred from the name; no methods are known |
| 7 constants are `NSString *const` | inferred from the name (`...Notification`, `...Name`, a settings key) |
| Bundle version `A`, `compatibility_version` and `current_version` `1.0.0`, `Info.plist` values | GUESS: Darling's defaults |

No Apple binary, private header or cache was read or inspected.

## Values we chose

The real values are not known; each constant holds its own name:

- `ICNAAppSessionDidRestartNotification`
- `ICNAAppSessionWillRestartNotification`
- `ICNAEventReporterLostSessionNotification`
- `kICInternalSettingsAllowSnapshotEveryLaunch`
- `kICNADebugDataName`
- `kICNASubtrackerNameAppDelegate`
- `kICNASubtrackerNameDeleteDecisionController`
