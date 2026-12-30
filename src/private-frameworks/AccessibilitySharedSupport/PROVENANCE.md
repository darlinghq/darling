# AccessibilitySharedSupport.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52078406984](https://github.com/cristim/darling/actions/runs/52078406984),
[run 52078550729](https://github.com/cristim/darling/actions/runs/52078550729),
[run 52078769341](https://github.com/cristim/darling/actions/runs/52078769341).

| Fact | Status |
|---|---|
| `AXSSVoiceOverAvailableTextualContextIdentifiers` | an array of 8 strings, [run 52078550729](https://github.com/cristim/darling/actions/runs/52078550729). The strings were not recorded, here the array is empty |
| The names for an identifier | a string for the first of the 8, nil for an unknown one and for nil, [run 52078550729](https://github.com/cristim/darling/actions/runs/52078550729). Here always nil |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
