# ContactsAutocompleteUI.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework,
except where the table says otherwise.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner): [run 52029439842](https://github.com/cristim/darling/actions/runs/52029439842), [run 52029892246](https://github.com/cristim/darling/actions/runs/52029892246).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, with the three classes between `CNExtendedAutocompleteResultWindow` and `NSWindow` |
| `CNAutocompleteSearchController` and `CNComposeRecipient` | names that Darling's dyld reported missing in a start of Find My without Apple's cache, asked for by `FindMyAppCore.framework` inside the application; their superclass, `NSObject`, is a guess and was not measured |
| The link in `/System/iOSSupport` | `FindMyAppCore.framework` asks for the framework there. That it is the same framework as the one in `/System/Library` is a guess, and so is that the macOS copy has `CNAutocompleteSearchController` and `CNComposeRecipient` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
