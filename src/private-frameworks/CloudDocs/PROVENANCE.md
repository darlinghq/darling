# CloudDocs.framework provenance

There is no public documentation. The names come from the import records of Freeform.
They were looked up with `dlopen`, `dlsym` and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner): [run 52163343095](https://github.com/cristim/darling/actions/runs/52163343095).

| Fact | Status |
|---|---|
| Value of `BRCloudDocsErrorDomain` | GUESS: the symbol's own name; the value is not taken from macOS |
| `BRLoggedInUserHasManagedAppleID` without an Apple Account: writes 1 byte, 0, to the first argument and 8 bytes, an `NSError`, to the second; both may be NULL; a third argument is not touched; the return register is 0 | measured, [run 52178397680](https://github.com/cristim/darling/actions/runs/52178397680) |
| `BOOL BRLoggedInUserHasManagedAppleID(BOOL *isManaged, NSError **error)`: the return type is `BOOL` and not `void`, and the meaning of the first value | inferred from the name |
| Error domain and code | not read on macOS; Darling returns `NSFeatureUnsupportedError` of `NSCocoaErrorDomain` |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
