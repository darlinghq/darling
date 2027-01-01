# ExpansionSlotSupport.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52051978351](https://github.com/cristim/darling/actions/runs/52051978351),
[run 52052651707](https://github.com/cristim/darling/actions/runs/52052651707),
[run 52053635272](https://github.com/cristim/darling/actions/runs/52053635272).

| Fact | Status |
|---|---|
| `MatchPlatformName` | measured with the model of the runner, with ten variants of it, with another model and with NULL: 1 only for the exact name |
| Its result for numbers other than 0 and 1 | none was seen |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
