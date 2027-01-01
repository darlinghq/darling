# BookLibraryCore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52068585964](https://github.com/cristim/darling/actions/runs/52068585964),
[run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639),
[run 52070118699](https://github.com/cristim/darling/actions/runs/52070118699).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `BLDownloadKindAudiobook`, `BLDownloadKindEBook`, `BLDownloadKindPDF`, `BLDownloadQueuePropertyIsPurchase`, `BLDownloadQueuePropertyStoreItemIdentifier`, `BLJaliscoDAAPClientErrorDomain` | guessed; macOS only told that the guesses are equal, [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639) |
| Texts of `BLDownloadQueuePurchaseFailedNotification`, `BLDownloadQueuePurchaseSucceededNotification` | unknown, 49 and 52 characters. They are not equal to our guesses, so here they are the names of the constants |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
