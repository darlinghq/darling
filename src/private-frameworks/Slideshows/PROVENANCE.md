# Slideshows.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545),
[run 52100021509](https://github.com/cristim/darling/actions/runs/52100021509).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `MPAnimationPath`, `OFNSViewController`, `OKMediaItem` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `kMPAuthoringSubtitles`, `kMPAuthoringTitleStrings`, `kMPSlideAnimatedCropCenterKey`, `kMPSlideAnimatedCropZoomKey`, `kOMSlideshowExport60FPSKey`, `kOMSlideshowExportHeightKey`, `kOMSlideshowExportPresetKey`, `kOMSlideshowExportWidthKey` | guessed; macOS only told that the guesses are equal, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) and [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545) |
| The five `kOMSlideshowSynopsis` variables | nil after the framework is loaded, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545). Their type is a guess, and what sets them is not known |
| `OKMediaItem`, `OFNSViewController` | on macOS these superclasses are in `OpusKit` and `OpusFoundation`, [run 52099800545](https://github.com/cristim/darling/actions/runs/52099800545), which do not exist here |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
