# AppleMediaServicesUIKitInternal.framework provenance

There is no public documentation. The type and initializer signatures come from the import records of applications that
link the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| SwiftUI type and initializer signatures (`OnBoardingActionButton.init(_:action:)`, `OnBoardingContent.TitleStyle.corpId(_:_:)`, `OnBoardingContent.init(_:alternateCaption:hideBackground:)`, `OnBoardingView<Background>.init(content:bundleIdentifier:primaryButton:secondaryButton:background:)`, `OnBoardingView: SwiftUI.View`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) symbol |
| SwiftUI `View` layout (`ZStack`/`VStack`/`Button` honoring `hideBackground`, `alternateCaption`, and optional `secondaryButton`) | guess (standard SwiftUI view composition over the stored properties) |
| Dylib versions `1.0.0`, 64-bit only | guess |
