# PassKitCore.framework provenance

The public classes and constants were in PassKit before; they follow Apple's PassKit documentation. The private names come
from the import records of applications that use the framework. Behavior was observed with `dlsym`, `dladdr`, public types
and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner): [run 52029439842](https://github.com/cristim/darling/actions/runs/52029439842),
[run 52029892246](https://github.com/cristim/darling/actions/runs/52029892246), [run 52030561852](https://github.com/cristim/darling/actions/runs/52030561852).

| Fact | Status |
|---|---|
| PassKit gets these classes and constants from PassKitCore, for macOS and for Mac Catalyst | measured |
| Superclasses, text of the constants | measured |
| Results of `PKLegacyTransitNetworkIdentifierForCredentialType` | a stub: it logs the call and gives nil, macOS has names for some types |
| `PKPassLibraryDidChangeNotification` | text measured, never posted here |
| Methods of `PKCurrencyAmount`, `PKPaymentService`, `PKPaymentSetupConfiguration`, `PKWalletVisibility` | unknown, they are stubs that log every message that `NSObject` does not have |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
