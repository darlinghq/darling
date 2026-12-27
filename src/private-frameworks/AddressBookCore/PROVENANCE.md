# AddressBookCore.framework provenance

There is no public documentation. The name comes from the import records of applications that use the framework.
Behavior was observed with `dlsym` and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner):
[run 52079627474](https://github.com/cristim/darling/actions/runs/52079627474).

| Fact | Status |
|---|---|
| Both `AddressBookCore` and `AddressBook` export the class `ABAddressBook`, and it is the same one | measured |
| The class is in `AddressBook` here, and `AddressBookCore` re-exports that framework | our own choice. Which other names `AddressBookCore` has on macOS was not looked at here. `ABGlobals.h` of `AddressBook` records the instant-message constants |
| Dylib versions `1.0.0`, 64-bit only | guess |
