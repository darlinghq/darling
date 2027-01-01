# TipsUI.framework Clean-Room Provenance

The names that Apple's Tips app imports from TipsUI and what those types need. `TipsUI.tbd` of the macOS SDK gives names, not behaviour. There is no public documentation.

| Fact | Source |
|---|---|
| The 130 imported symbol names, and so the signatures and which members are final | The imports of the Tips app's own executable, demangled with `swift-demangle` |
| `ContentMessageViewModel.init(error:defaultMessage:)` being a convenience initialiser; `DocumentAssetViewModel`'s initialiser and `player` setter; the Objective-C classes | `TipsUI.tbd` |
| `TipView.init(collection:tip:contentModel:)` | Imported; not in the SDK's `.tbd` |
| `MacHelpContentModel.init()` | Own addition (an `NSObject` subclass needs one); not in the `.tbd` |
| Behaviour of `TipsCore` and `PegasusAPI` types | Darling's own frameworks |
| There is no content: the model is loaded from the start, lookups and item lists are empty, searches complete at once | Darling has none and asks no service |
| The texts of the message views | Own wording |
| `updateContent` and `appActive` send `contentDidUpdate` on the main queue; `updateSearchResults` calls `searchQueryCompleted` before it returns | GUESS |
| The case of `ContentMessageType`; the raw values of `SearchLocation` (the case names); `tipsWindowDefaultHeight` is 600 | GUESS |
| `additionalContext` and the error of a `ContentMessageViewModel` are not shown | GUESS |
| `RemoteImageView` loads the URL its caller gives with `AsyncImage`; the default placeholder is clear | GUESS from the name |
| `DocumentAssetViewModel.load()` makes an `AVPlayer` for the video URL of the `TPSAssetsInfo` it was given and does not start it; `resetVideo` pauses and rewinds, `replayVideo` rewinds and plays; `RemoteVideoView` shows that player | GUESS from the names |
| The two bindings of `RemoteVideoView` are not written | What they report is not known |
| `onTipActionURL` and `onAttributionAction` never call their handler | No tip is shown |
| `TipsAnalyticsHelper` keeps what is set, records and sends nothing | Deliberate |
| `TPSImageAssetController` is a stub; unknown messages are logged and answer nil or zero | GUESS of the superclass; `<darling-stub-class.h>` |
| Versions `1.0.0`, bundle version `A`, 64-bit only | Darling's default (the `.tbd` has current version `822.2.8`); the `.tbd`'s install name and targets |
