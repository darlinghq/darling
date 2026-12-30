# SPOwner.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52070613248](https://github.com/cristim/darling/actions/runs/52070613248),
[run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588),
[run 52071264977](https://github.com/cristim/darling/actions/runs/52071264977).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Text of `SPSeparationAlertUserInfoLocationKey` | guessed; macOS only told that the guess is equal, [run 52070613248](https://github.com/cristim/darling/actions/runs/52070613248) |
| Texts of `SPBeaconSharingErrorDomain`, `SPCommandErrorDomain`, `SPSeparationAlertLeftBehindDevicesCategoryIdentifier`, `SPSeparationAlertLeftBehindItemsCategoryIdentifier`, `SPSeparationAlertLeftWhileTravelingDevicesCategoryIdentifier`, `SPSeparationAlertLeftWhileTravelingItemsCategoryIdentifier`, `SPSeparationAlertUserInfoBeaconIdentifiersKey`, `SPSeparationAlertUserInfoSafeLocationKey` | unknown, 57, 51, 64, 62, 72, 70, 37, 32 characters. They are not equal to our guesses, so here they are the names of the constants |
| `SPBeaconRoleIdOther` | read with `dlsym`, [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588). That it is an `NSInteger` is a guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
