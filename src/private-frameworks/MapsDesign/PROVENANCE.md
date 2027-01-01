# Provenance: MapsDesign.framework

- **Install path**: `/System/iOSSupport/System/Library/PrivateFrameworks/MapsDesign.framework/Versions/A/MapsDesign` (Mac Catalyst private SwiftUI/UIKit design-system framework).
- **Clean-room sources**:
  - Exported Swift symbol list (624 symbols) from uncached dynamic linker demand analysis (rung 5).
  - Public SwiftUI, UIKit (`UIMutableTraits`, `UITraitDefinition`, `UIImage`, `UIColor`, `UIView`, `UIEdgeInsets`), Foundation (`UUID`, `AttributedString`, `NSValue`), and CoreGraphics (`CGFloat`, `CGSize`) interfaces (rung 3).
- **Unobserved / inferred details (`GUESS`)**:
  - Numeric layout constants in `MapsDesignConstants` (`Spacing`, `Sizes`, `ColumnViews`, `GridLayouts`), `VerticalSpacing.SpacingSize`, `CardHeaderExpansionState` raw values, and placeholder asset/color names are clean-room defaults (`GUESS`).
  - `ListCellProviding` default property values (`active == true`, empty arrays, `nil` optionals), `CardButtonViewModel` factory titles/SF-symbol names (`"Done"`, `"xmark"`, `"square.and.arrow.up"`), and `MapsDesignAccessibilityString.identifierString` prefixes are clean-room defaults (`GUESS`).
  - SwiftUI view body compositions and layout behavior are clean-room implementations driven by the stored view-model properties and closures (`GUESS`).
  - Unreferenced auxiliary enum cases (such as `ContainerSize.compact`, `CarInputType`, `OfflineState.notDownloaded`) and fallback `UITraitDefinition` defaults are clean-room additions (`GUESS`).
