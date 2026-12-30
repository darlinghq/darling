# NotesAnalytics.framework provenance

New code with only the names that Notes imports from NotesAnalytics. It records no usage data and sends nothing.

| Fact | Source |
|---|---|
| Framework name, the 12 exported names | Notes' import list |
| `ICNAController`, `ICNAEventReporter`, `ICNAOptedInObject`, `ICNASnapshotBackgroundTask`, `ICNASnapshotReporter` are classes | the import list |
| Superclass `NSObject` of each class | inferred from the name |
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

## Methods

Added from the list of methods that Notes was seen to call in a guest run. The names and the receiving classes come from that list; every argument and return type not spelled out by a name is a GUESS.

| Method | Behaviour |
|---|---|
| `sharedController` | GUESS: one instance, made on first use |
| `isOptedInForAnalytics` | `NO`: nothing is recorded |
| `appDelegate`, `setAppDelegate:` | GUESS: unretained delegate property |
| `startAppSession`, `startSessionWithReferralURL:referralApplication:` | GUESS: do nothing (no analytics recorded) |
| `sharedReporter` (`ICNASnapshotReporter`) | GUESS: one instance, made on first use |
| `submitMiniSnapshot` (`ICNASnapshotReporter`) | GUESS: do nothing (no analytics recorded) |
| `initWithAnalyticsController:eventReporter:snapshotReporter:` (`ICNASnapshotBackgroundTask`) | GUESS: retains the three arguments and releases them on `dealloc` |
