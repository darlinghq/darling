# PhotosUIFoundation.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391),
[run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160),
[run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574),
[run 52111958503](https://github.com/cristim/darling/actions/runs/52111958503),
[run 52113113412](https://github.com/cristim/darling/actions/runs/52113113412),
[run 52117672620](https://github.com/cristim/darling/actions/runs/52117672620).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391). Not imported, only measured as superclasses: `PXScrollViewController`, `PXSectionedObjectReference` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `PXActionParameterKeyContent`, `PXActionTypeAddContent`, `PXActionTypeEdit`, `PXActionTypeHelp`, `PXActionTypeNew`, `PXAssetActionErrorDomain`, `PXAssetCollectionActionTypeCreateMemory`, `PXUserDefaultsIncludeSharedWithYou` | guessed; macOS only told that the guesses are equal, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391) and [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160) |
| Results of the functions | measured with inputs of our own, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391), [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160), [run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574) and [run 52111958503](https://github.com/cristim/darling/actions/runs/52111958503). The code is our own and gives these results, except for the rows below |
| Order of points, rectangles and numbers in the arguments | guess. It makes no difference on x86_64, where the functions were measured, but it does on arm64 |
| `PXClamp` | measured as the largest of the first value and the smaller one of the others, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391) and [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160). That the first one is the lower limit is a guess |
| `PXDataSourceIdentifierNull`, `PXTilingCoordinateSpaceIdentifierNull`, `PXSizeNull` | read by their symbols from the read-only constants, 8, 8 and 16 bytes, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160) |
| `PXSimpleIndexPathNull` | the result of `PXSimpleIndexPathFromIndexPath` without an index path, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160) |
| `PXEdgeInsetsZero`, `PXRectUnit`, `PXTileGeometryNull` | guess, from the names |
| `PXEdgeInsetsTouch` | unknown, all four numbers are 0 here |
| `PXLocalizedVideoDuration` | our format is equal to the text of macOS in English, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391), [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160) and [run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574). It takes a formatter that can be nil, [run 52113113412](https://github.com/cristim/darling/actions/runs/52113113412). What the formatter changes and the texts of other languages are not known. Numbers that are not finite aborted on macOS, but only in calls that left the formatter out. Here they are logged and count as 0 |
| `PXStringWithValidatedFormat`, `PXLocalizedStringWithValidatedFormat` with a format that does not fit | macOS returns a text of 35 characters, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391). Here it is logged and the format itself is returned |
| `PXDebugDescriptionFromSystemAuthenticationType` | only the lengths were recorded, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160). Here every number has the same text of our own. What the numbers mean is not known |
| Subsystem and category of `PXAssertGetLog` | guess |
| `px_dispatch_queue_wait` with an infinite time | macOS returns at once on x86_64, [run 52117351352](https://github.com/cristim/darling/actions/runs/52117351352). Here it waits for the queue |
| Errors for copying and pasting edits | domain and code measured, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160). The debug description is our own, and two more entries of `userInfo` are missing |
| `PXFontWithTextStyleSymbolicTraits` | that the styles 1 to 12 give a font, and the bold trait, measured, [run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574). Size: a guess, the system font size for every style, macOS has several. The weights of the styles are not known, and other traits are only logged. Style 0 aborts on macOS, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160); here it is logged |
| `PXMonospacedNumberFontWithSizeAndWeight` | as wide as the regular font on macOS with every weight that was tried, [run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574) and [run 52111958503](https://github.com/cristim/darling/actions/runs/52111958503). The type of the weight is a guess |
| `PXSolariumEnabled` | YES on macOS 26, [run 52111312391](https://github.com/cristim/darling/actions/runs/52111312391). Here it is NO, because AppKit does not have that look |
| `PXDisplayAssetFetchResultFromArray` | counts and gives its objects as on macOS, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160) and [run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574). Here it is an array. At least one of `firstObject`, `lastObject` and going through it aborted on macOS when it held numbers and not assets; here all of them work |
| `PXIterateAsynchronously` | calls its completion if the count is 0, [run 52111958503](https://github.com/cristim/darling/actions/runs/52111958503). Otherwise it gives its block arguments that are not known, [run 52113113412](https://github.com/cristim/darling/actions/runs/52113113412); here it logs and does nothing |
| `NSIndexPathsFromPXIndexPathSet` | an empty array for nil, [run 52111801574](https://github.com/cristim/darling/actions/runs/52111801574). For a set it logs and returns an empty array |
| `PXPresentationEnvironmentForSender` | nil for nil and for a view without a window, [run 52111582160](https://github.com/cristim/darling/actions/runs/52111582160). Here it is always nil, and it logs |
| `PXViewSpecContextForMemoryTile`, `PXViewSpecOptionsWithTitleFontName` | unknown, they log and return NULL |
| The seven Swift names that Photos imports | missing |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
