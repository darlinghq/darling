# Provenance: AccessibilitySettingsUI.framework

- **Install path**: `/System/Library/PrivateFrameworks/AccessibilitySettingsUI.framework/Versions/A/AccessibilitySettingsUI` (private SwiftUI framework).
- **Clean-room sources**:
  - Exported Swift symbol list (2 symbols: `AXSUIVoiceOverSpeechView` nominal type descriptor and `init(overrideSettings:)` constrained `where Content == SwiftUI.EmptyView`) from uncached dynamic linker demand analysis (rung 5).
  - Public `SwiftUI` (`View`, `EmptyView`, `VStack`, `Text`) and `Foundation` interfaces (rung 3).
- **Unobserved / inferred details (`GUESS`)**:
  - Internal `AccessibilitySettingsUIShims` header forward-declaring `@interface AXSettings : NSObject` matches the Objective-C class name ABI (`__C.AXSettings`) without linking an unmerged private Objective-C framework (`GUESS`).
  - `AXSUIVoiceOverSpeechView.body` layout (`VStack` with `"Speech"` title and optional trailing content) and the convenience `overrideSettings` accessor and `@ViewBuilder` initializer are clean-room defaults (`GUESS`).
