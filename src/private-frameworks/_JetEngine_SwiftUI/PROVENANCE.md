# _JetEngine_SwiftUI.framework provenance

Two view modifiers and their two opaque result types, the four names that the App Store imports from it. It is built only where `SwiftUI.framework` is.

| Fact | Source |
|---|---|
| The names, the argument types and that `actionDispatcher` is generic over a subclass of `BaseObjectGraph` | The App Store's import list, read from the raw mangled names |
| The source exports the four names | Built on a hosted Mac against the macOS SwiftUI (run 52189888370) |
| Both modifiers return the view as it is | GUESS; no imported name reads an object graph from the environment |

The two other names that the App Store's import list places in `_JetEngine_SwiftUI`, `BaseObjectGraph.inject` and `injectIfAvailable`, are exported by `JetEngine`.

Test: `tests/jetengine_swiftui.swift`, against this module.
