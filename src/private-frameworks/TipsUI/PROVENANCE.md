# TipsUI.framework Clean-Room Provenance

The names that Apple's Tips app imports from TipsUI and what those types need. `TipsUI.tbd` of the macOS SDK gives names, not behaviour. There is no public documentation.

| Fact | Source |
|---|---|
| The 130 imported symbol names, and so the signatures and which members are final | The imports of the Tips app's own executable, demangled with `swift-demangle` |
| `ContentMessageViewModel.init(error:defaultMessage:)` being a convenience initialiser; `DocumentAssetViewModel`'s `player` setter; the Objective-C classes | `TipsUI.tbd` |
| `SearchResultsModel` is `Observable`; `DocumentAssetViewModel` is an `ObservableObject` | The conformances in `TipsUI.tbd` |
| `NSObject` as the superclass of the Objective-C classes | GUESS |
| `TipView.init(collection:tip:contentModel:)` | Imported; not in the SDK's `.tbd` |
| `MacHelpContentModel.init()` | Not in the `.tbd`. Tips imports no initialiser of the class, so it can create one only through `alloc`/`init` |
| Behaviour of `TipsCore` and `PegasusAPI` types | Darling's own frameworks |
| There is no content: the model is loaded from the start, lookups and item lists are empty, searches find nothing and complete later on the main queue | Darling has none and asks no service |
| The texts of the message views | Own wording |
| `updateContent` and `appActive` send `contentDidUpdate`, and `updateSearchResults` calls `searchQueryCompleted`, later on the main queue | GUESS |
| The case of `ContentMessageType`; the raw values of `SearchLocation` (the case names); `tipsWindowDefaultHeight` is 600 | GUESS |
| A message view shows the default message, else the description of the error, else our no-content text, with a title of our own for an error; `additionalContext` is not shown | GUESS |
| `RemoteImageView` loads the URL its caller gives with `AsyncImage`; the default placeholder is clear | GUESS from the name |
| `DocumentAssetViewModel`'s methods do nothing, its `player` stays nil and `RemoteVideoView` shows the no-content message; its two bindings are never written | There is no content: `featuredAssetViewModel`, the only way Tips gets a view model, is always nil |
| `onTipActionURL` and `onAttributionAction` never call their handler | No tip is shown |
| `TipsAnalyticsHelper` keeps what is set, records and sends nothing | Deliberate |
| `TPSImageAssetController` is a stub; unknown messages are logged and answer nil or zero | `<darling-stub-class.h>` |
| Versions `1.0.0`, bundle version `A`, 64-bit only | Darling's default (the `.tbd` has current version `822.2.8`); the `.tbd`'s install name and targets |
