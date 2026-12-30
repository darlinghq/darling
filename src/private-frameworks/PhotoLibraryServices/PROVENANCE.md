# PhotoLibraryServices.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545),
[run 52100021509](https://github.com/cristim/darling/actions/runs/52100021509).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `PLDaemonJob`, `PLEditSource`, `PLManagedObject`, `PLVirtualResource` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `PLAccountStoreDidChangeNotification`, `PLCloudCommentsDidChangeNotification` | guessed; macOS only told that the guesses are equal, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| Texts of `PLForegroundMonitorPhotosBGNotification`, `PLForegroundMonitorPhotosFGNotification`, `PLNotificationKeepOriginalsChanged` | unknown. They are not equal to the name of the constant, which is used here |
| `PLRecentlyDeletedDurationDays` | its first 4 bytes were read by its symbol, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545). That it is an `NSInteger` is a guess |
| `PLIsCloudPhotoLibraryEnabledForCurrentUser`, `PLIsCloudPhotoLibraryRestricted`, `PLCloudPhotoLibraryKeepOriginalsIsEnabled`, `PLCanEnableSharedStreamsForAccount(nil)` | NO on a Mac without an account, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545). Their arguments are guesses. Here they are always NO |
| `PLPrettyPrintPList` | gives a text that is not equal to `-description`, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545). Here it is `-description` |
| `PLResourceLocalAvailabilityName`, `PLResourceLocalAvailabilityTargetName`, `PLResourceRemoteAvailabilityName`, `PLResourceTypeName` | give a text for a number, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545). Only the lengths were recorded. Here the text is the number. The width of the argument is a guess |
| `PLShouldShowSharedLibrarySetting` | crashes with nil, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545). That it needs an argument is a guess. It logs and returns NULL |
| The other functions | unknown, they log and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
