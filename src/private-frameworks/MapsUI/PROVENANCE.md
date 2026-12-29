# MapsUI.framework provenance

There is no public documentation. The names come from the import records of Maps. Behavior was observed with `dlsym`, public types
and the public Objective-C runtime in a Mac Catalyst process on macOS 26.7.3 (x86_64, hosted runner, English). No headers,
instruction listings, or method or instance variable lists were read.

| Fact | Status |
|---|---|
| Maps links the framework in `/System/iOSSupport` | from its import records. macOS also has a directory `MapsUI.framework` in `/System/Library/PrivateFrameworks`, [run 52041205708](https://github.com/cristim/darling/actions/runs/52041205708); it was not examined and is missing here |
| Superclasses of the 78 classes and of `MUPlaceSectionRowView`, `MUActionRowItemViewModel`, `MUImpressionsCalculator` | measured, [run 52041205708](https://github.com/cristim/darling/actions/runs/52041205708) and [run 52045412750](https://github.com/cristim/darling/actions/runs/52045412750) |
| Sizes that are constants | measured, [run 52043278390](https://github.com/cristim/darling/actions/runs/52043278390): a value was read only if its address was in `__TEXT,__const` |
| Texts of the 11 notification and event names | measured, [run 52041205708](https://github.com/cristim/darling/actions/runs/52041205708) and [run 52045412750](https://github.com/cristim/darling/actions/runs/52045412750) |
| Results of `HTMLStringForURLWithLabel` and `HTMLBodyWrapperStringWithFormat` | measured, [run 52045412750](https://github.com/cristim/darling/actions/runs/52045412750), with labels that hold one character each, for all characters up to U+FFFF except U+0000 and the surrogates |
| `MUPlacePlatterCornerRadius`, `kMUPlaceHorizontalStackSpacing`, `MUPlaceSectionHeaderLeadingSpacingForInitialOffset` | measured with chosen arguments, [run 52045412750](https://github.com/cristim/darling/actions/runs/52045412750). What the argument of the second one means is unknown |
| Size and weight of the two fonts | measured with the default text size. The sizes, and that the weights differ, were checked again in [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306); the log of the first run was deleted, because it also held texts of macOS. Following the text size of the user is a guess |
| Text style of the header font | on macOS its descriptor says Title 3; here the font is a semibold system font without that style |
| `MURegisterForButtonShapeEnablementChanges` | the selector is called for `UIAccessibilityButtonShapesEnabledStatusDidChangeNotification`, [run 52045412750](https://github.com/cristim/darling/actions/runs/52045412750); other notifications than the three that were posted are unknown |
| The same calls to the functions that are not stubs, built on the Mac | gave the same results as macOS, except for the text style of the header font (this was before Darling got its own wording for the label), [run 52045412750](https://github.com/cristim/darling/actions/runs/52045412750) |
| Label of a link without a label | Darling's own wording, always in English. That macOS has a label for it was measured, [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Contents of the settings (`MapsUIConfig_...`) | unknown, here a number and a pointer that are 0 |
| `HTMLStringForPhoto`, `MUHTMLStringForAnnotatedSnapshotImageWithMapItems`, `annotatedSnapshotImageWithMapItems`, `imageWithPlaceholderAndLoadHandler` | unknown, they log the call and return nil. On macOS the last one returned an `LPImage` for a load handler without a placeholder; that log was deleted for the same reason |
| 13 Swift names (`EdgeLayout`, `ItemPreloader`, `ConstraintLayout`, `RNGEOConversions` and two string properties) | names from Maps import records; implementations are guesses (no Apple binary or header inspected) |
| Dylib versions `1.0.0` | guess |
