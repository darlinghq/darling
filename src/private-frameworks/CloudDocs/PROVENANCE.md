# CloudDocs.framework provenance

There is no public documentation. The names come from the import records of Freeform.
They were looked up with `dlopen`, `dlsym` and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner): [run 52163343095](https://github.com/cristim/darling/actions/runs/52163343095).

| Fact | Status |
|---|---|
| Value of `BRCloudDocsErrorDomain` | measured |
| Other names | `BRLoggedInUserHasManagedAppleID`, which Freeform imports, is missing: on macOS it writes through its arguments and crashes without them, so its signature is unknown: [run 52176110345](https://github.com/cristim/darling/actions/runs/52176110345) |
| Dylib versions `1.0.0`, 64-bit only | guess |
