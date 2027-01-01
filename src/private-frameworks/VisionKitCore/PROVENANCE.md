# VisionKitCore.framework Clean-Room Provenance

Darling implementation (version `A`) of the image analyzer, its overlay view and background removal, for images in which there is nothing to find. Everything else only links, loads and forwards through `<darling-stub-forwarding.h>`.

| Fact | Source |
|---|---|
| Install name, and the 107 exported names (34 classes, 34 metaclasses, 39 other symbols) | Static Mach-O export metadata from a macOS dyld shared cache (names only) |
| Superclass chain of each of the 34 classes | Public objc runtime on a hosted macOS 26.7.3 runner (not a Darling guest), run 51956038802 of `cristim/darling` |
| 32 symbols in `__TEXT` and 7 outside it | `dlsym` and segment bounds, same run |
| Values of the 7 `NSString` constants | Same run |
| Declarations of `VKImageAnalysis`, `VKCImageAnalysis`, `VKCImageAnalyzer`, `VKCImageAnalyzerRequest`, `VKCImageAnalysisOverlayView`, `VKCRemoveBackgroundRequest`, `VKCRemoveBackgroundRequestHandler`, `vk_cgImageRemoveBackground` and `vk_cgImageRemoveBackgroundWithDownsizing` | `VisionKitCoreSPI.h` in WebKit's published source, commit `92a1effb9e71` |
| Their behavior for images in which there is nothing to find, for requests without an image and for cancelled requests | Black-box observation on macOS 26.7.3; `tests/src/visionkitcore_analyzer.m` |
| No text, code or subject is ever found, and no language is supported | Not like macOS: Darling does not recognize anything yet |
| 18 of the `__TEXT` symbols are functions returning `NULL` with no side effects | GUESS: signatures, behaviors, and whether they are functions or read-only data are unknown. A caller expecting a floating-point or struct return gets an undefined value |
| The other 12 `__TEXT` symbols (`VKCImageRemoveBackground*`, `VKMMininumQuadSideLength`, `VKMMultiplyQuadSideLengthScaler`, `VKMenuTag*`) are `const long` constants equal to 0 | GUESS from the names: types and values are unknown |
| `compatibility_version` and `current_version` `1.0.0` | GUESS: placeholders, the real values are not known |
| Linked libraries | Chosen for what the stub itself needs; not a claim about Apple's load commands |
| Forwarding behavior | Darling repository convention |

Known gap: the original has one more export, a Swift symbol whose name is not known. It is not defined here.

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
Other methods, properties and protocols of the real classes are unknown; the ivars are Darling's own.
