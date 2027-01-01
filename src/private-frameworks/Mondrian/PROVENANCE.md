# Mondrian.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638),
[run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132),
[run 52080747455](https://github.com/cristim/darling/actions/runs/52080747455),
[run 52080831115](https://github.com/cristim/darling/actions/runs/52080831115),
[run 52081629082](https://github.com/cristim/darling/actions/runs/52081629082).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `MOMediaViewCellDefaultReuseIdentifier`, `MOMediaViewSupplementaryViewSectionFooterDefaultReuseIdentifier`, `MOPhotosMomentsViewElementKindMainFooter`, `MOPhotosMomentsViewElementKindMainHeader` | guessed; macOS only told that the guesses are equal, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| `MOGridLocationZero`, `MOGridSizeUnit`, `MOGridRectInvalid` | guessed; macOS only told that the guesses are equal, [run 52080747455](https://github.com/cristim/darling/actions/runs/52080747455) |
| The three numbers `kMOMediaItemThumbnailResolutionLow`, `kMOMediaItemThumbnailResolutionNatural` and `kRecommendedVisibleContentPreparationWaitDelay` | read by their symbols from the read-only constants, [run 52080831115](https://github.com/cristim/darling/actions/runs/52080831115). Their types are guesses |
| The type of the instance variable `MOMediaItem._url` | guess, from its name |
| `MORectWithAspectRatioCenteredInsideRect`, `NSStringFromMOGridSize` | measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) and [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132) |
| `MOGridSizeForAspectRatio` | measured in steps of 0.005, [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132). The limits 1/2.9, 1/1.9, 1.9 and 2.9 are a guess within a step |
| `MOGetLog` | one log object, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638). Its names are our own |
| The other functions | unknown, they log and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
