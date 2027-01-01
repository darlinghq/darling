# Where the facts come from

No Apple binary, SDK header or Swift interface was read.

| What | Source |
| --- | --- |
| `UIView.appEntityIdentifier`, `appIntentsDataSource` of collection and table views, their two protocols | Apple's public documentation. Their behavior has not been compared with Apple's: the SDKs of macOS and iOS 26 do not have them. |
| `UISceneAppIntent`, `AppIntentSceneDelegate`, `UIScene.ConnectionOptions.appIntent`, `TargetContentProvidingIntent` | Apple's public documentation |
| The default `contentIdentifier` | Documented; the name of a nested type is a black-box result ([run](https://github.com/cristim/darling/actions/runs/52041648357)) |
| `DisplayRepresentation.Image.init?(systemName:tintColor:symbolConfiguration:)` | Declared in the public documentation; when it is nil, equal and encodable, and what a pattern color does, are black-box results ([run](https://github.com/cristim/darling/actions/runs/52040982489), [patterns](https://github.com/cristim/darling/actions/runs/52044005858)) |
| `IntentSceneConfigurator`, `IntentSceneConfiguration`, `AppManager.sceneConfigurator`, `UIAppIntentInteraction`, `UIView.setRepresentedAppEntity(_:)`, `_AppIntentExecution`, `_AppIntentProjection` | Only their names and types, from the symbols that applications import. They are not public API. |

Marked GUESS in the source: what the names in the last row do, and the versions they are available from. Also a guess is
the identifier in `Info.plist`.

Nothing in Darling runs an intent. The scene methods are therefore never called, and the scene of an intent is always nil.
