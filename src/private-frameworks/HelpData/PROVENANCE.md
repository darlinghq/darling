# HelpData.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52056255635](https://github.com/cristim/darling/actions/runs/52056255635),
[run 52056369710](https://github.com/cristim/darling/actions/runs/52056369710),
[run 52056981771](https://github.com/cristim/darling/actions/runs/52056981771).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of 17 constants | guessed from their names and from the public `help:` URLs; macOS only told that the guesses are equal, [run 52056255635](https://github.com/cristim/darling/actions/runs/52056255635) and [run 52056369710](https://github.com/cristim/darling/actions/runs/52056369710) |
| Texts of the other ten constants | unknown. They are not equal to our guesses, so here they are the names of the constants |
| `DDMObject` | the measured superclass of `DDMTocItem` and `DDMTopic` |
| `DDMAssetURLProtocol` | macOS took none of seven requests (https, http, file, help, about and two invented schemes), [run 52056369710](https://github.com/cristim/darling/actions/runs/52056369710). Which ones it takes is unknown, here it takes none. The canonical request is the same request, as on macOS |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
