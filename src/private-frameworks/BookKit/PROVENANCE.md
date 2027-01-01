# BookKit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52066011198](https://github.com/cristim/darling/actions/runs/52066011198),
[run 52067196507](https://github.com/cristim/darling/actions/runs/52067196507).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `kBKAgentLibraryUpdatedNotification`, `kBKAgentMetadataKeyPath`, `kBKAgentRestartedNotification` | guessed; macOS only told that the guesses are equal, [run 52066011198](https://github.com/cristim/darling/actions/runs/52066011198) |
| Text of `kBKAgentMetadataKeyGeneratedItemId` | unknown, 17 characters. It is not equal to our guesses, so here it is the name of the constant |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
