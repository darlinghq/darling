# PreferencePanesSupport.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52056255635](https://github.com/cristim/darling/actions/runs/52056255635),
[run 52056369710](https://github.com/cristim/darling/actions/runs/52056369710),
[run 52056847855](https://github.com/cristim/darling/actions/runs/52056847855),
[run 52056981771](https://github.com/cristim/darling/actions/runs/52056981771).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `stringForObjectValue:` | measured for two strings, a number, nil, an array and a URL, [run 52056369710](https://github.com/cristim/darling/actions/runs/52056369710) |
| `getObjectValue:forString:errorDescription:` | measured for six strings and nil, [run 52056847855](https://github.com/cristim/darling/actions/runs/52056847855) |
| `isPartialStringValid:newEditingString:errorDescription:` | a new formatter of macOS says NO to every text that is not empty, [run 52056847855](https://github.com/cristim/darling/actions/runs/52056847855). Apps probably set first what is allowed; how is unknown. Here `NSFormatter` answers, which allows every text |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
