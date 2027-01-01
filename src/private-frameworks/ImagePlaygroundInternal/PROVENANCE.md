# ImagePlaygroundInternal.framework Clean-Room Provenance

The names that Apple's Image Playground app imports from ImagePlaygroundInternal and what those types need. `ImagePlaygroundInternal.tbd` of the macOS SDK gives names, not behaviour. There is no public documentation.

| Fact | Source |
|---|---|
| The 74 imported symbol names, and so the signatures and which members are final | The imports of the Image Playground app's own executable, demangled with `swift-demangle` |
| `PlaygroundHomeViewModel` is `Observable` on a Mac (ours keeps its state in an `Observable` object) | The conformances in `ImagePlaygroundInternal.tbd` |
| `DisplayableImage` has no cases: Darling makes no image and offers none of the photo library, and the app imports no case | Deliberate |
| The representation of `DisplayableImage` is PNG data | GUESS |
| `CreationViewStyle` and `PickerMode` have only the case that the app imports | Deliberate |
| `NSObject` as the superclass of `GPAppleConnectTokenProvider`; unknown messages are logged and answer nil or zero (`<darling-stub-class.h>`) | GUESS |
| `composingViewDidAppear` is always false; `enterComposing` only logs | There is no composing view |
| `openFile(at:)` does not read the file; the view says that it was not opened | GUESS |
| `forceDarkMode` sets the preferred colour scheme of the view | GUESS from the name |
| The other arguments of the view model's initialiser are ignored | Nothing of ours uses them |
| The texts of the view and the log | Own wording |
| The action types are empty; optional actions are nil, the others only log; `shareData` is empty. No view publishes them as focused values, so the app's commands for them should stay disabled | Deliberate; that the commands are disabled is a GUESS |
| `debugSettings(_:)` returns the view unchanged; `setClientIdentity` does nothing | Nothing reads either |
| `ServicesFetcher` has no service | Deliberate |
| The app calls the initialising entry of `ServicesFetcher`, `SessionUndoManager` and `PlaygroundHomeViewModel`, so it allocates the object itself. Each of ours holds at most one word | The imports; that no size of Apple's build which is smaller than ours is used is a GUESS |
| Versions `1.0.0`, bundle version `A`, 64-bit only | Darling's default (the `.tbd` has current version `148.2.4`) |
