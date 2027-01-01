# MultitouchSupport.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52078406984](https://github.com/cristim/darling/actions/runs/52078406984),
[run 52078550729](https://github.com/cristim/darling/actions/runs/52078550729),
[run 52078769341](https://github.com/cristim/darling/actions/runs/52078769341).

| Fact | Status |
|---|---|
| Texts of `_mthid_kMTHIDDeviceTypeTrackpad`, `_mthid_kMTHIDPropertyDeviceID`, `_mthid_kMTHIDPropertyDeviceType` | guessed; macOS only told that the guesses are equal, [run 52078550729](https://github.com/cristim/darling/actions/runs/52078550729) |
| `_mthid_anyAvailableDevice`, `_mthid_copyAvailableDevicesInfo` | NO and an empty array on the runner, which has no trackpad, [run 52078550729](https://github.com/cristim/darling/actions/runs/52078550729). The elements of the array are not known, and that the caller releases it is a guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
