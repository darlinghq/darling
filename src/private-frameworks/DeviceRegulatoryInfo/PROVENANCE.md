# DeviceRegulatoryInfo.framework provenance

The Swift names that System Information imports from DeviceRegulatoryInfo. Darling has no regulatory documents, so the
library finds none.

| Fact | Source |
|---|---|
| Names, signatures and enum cases | the imports of the System Information app, demangled |
| `current_version` `1.2.2`, `compatibility_version` `0.0.0`, bundle version `A` | the SDK's `DeviceRegulatoryInfo.tbd` |
| Both classes are final | the app imports their members directly and no dispatch thunks, and the `.tbd` lists no thunks |
| The enum payloads have labels | the form of the case symbols; the labels `url`, `reason` and `progress` are GUESSES, the symbols do not contain them |
| The order of the enum cases | GUESS. The library is built with library evolution, so clients do not depend on it |
| The two streams of `DRIMobileAssetManager` are isolated to the actor | GUESS from the app importing its `Actor` conformance, which a client needs to switch to the actor |
| No URL, no assets, streams that end at once, and an update that fails | Darling's own behavior |
| The text for a failed update | Own text |

No Apple library was inspected or run for this. The `.tbd` lists more names (`RegulatoryAssetUpdateError`, and
`prefetch()`, `cancelFetch()`, `pdfURL` and `downloadProgress` of `DRIMobileAssetManager`). They are not provided,
because none of the apps that were checked imports them.
