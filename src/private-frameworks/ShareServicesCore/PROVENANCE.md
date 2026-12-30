# ShareServicesCore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52070613248](https://github.com/cristim/darling/actions/runs/52070613248),
[run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588),
[run 52071264977](https://github.com/cristim/darling/actions/runs/52071264977).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured. `SBLShareKitManager` is not imported, only measured as a superclass |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `kSBLPreSharingAlertCancelButtonTitle`, `kSBLPreSharingAlertConfirmButtonTitle`, `kSBLPreSharingAlertMessage`, `kSBLPreSharingAlertNeeded`, `kSBLPreSharingAlertTitle`, `kSBLSelectionCustomThumbnailKey`, `kSBLSelectionTitleKey`, `kSBLShareKitFullscreenKey`, `kSBLShareKitPublishLocationKey`, `kSBLShareKitScreenInfoKey`, `kSBLShareKitSharedAlbumActionKey`, `kSBLShareKitWindowKey`, `SBLShareKitSharingParameterBounds`, `SBLShareKitSharingParameterImage` | guessed; macOS only told that the guesses are equal, [run 52070613248](https://github.com/cristim/darling/actions/runs/52070613248) and [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
