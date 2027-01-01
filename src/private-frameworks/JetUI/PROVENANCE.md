# Where JetUI's names and behaviour come from

Apple publishes nothing about this private framework. What was read: the names that the App Store's executable
imports, the answers of the hosted Mac runs cited below to questions about those names, and the guest logs cited
below of what the App Store sent to Darling's JetUI.

## Names
From the import table of the macOS App Store application: mangled Swift names and C symbol names. Types,
signatures and argument labels are read from those names.

## Measured on a hosted Mac, by asking the runtime about names we already held
- Run 52181769277: which protocols are class-bound (only `JetTraitEnvironment` of the ones declared here,
  without a witness table, hence `@objc`), that no type declared here is generic, `JUMeasurements` is 32 bytes.
- Run 52186381310: the values of the twelve content size category constants equal the strings used here (the
  log prints only equal or not).

- Run 52189837809: `JUMeasuringSizeExpanded` is 10000 by 10000 and `JUMeasurementsZero` is all zero (both read from
  the named data symbols).

## Declarations that no imported name lists (forced by the signatures)
`JetTraitEnvironment`, `CustomTextStyle`, `CustomLayout.Layout`'s constraint, the cases of the two stack
`Alignment` enums and `DisjointStack.EdgePosition.unanchored`.

## INFERRED (our choices, not measured)
- Import names show no Objective-C selectors. `traitCollection` was seen sent to an `NSView` subclass (guest run
  b137, 2026-12-29); the requirement of that name in `JetTraitEnvironment`, and the properties and constructors
  of `JUTraitCollection`, are our choices.
- The raw values of `JUTraitEnvironmentLayoutDirection` (those of UIKit's enum) and the whole of
  `JUUserInterfaceSizeClass`, its raw values included: no named symbol shows them.
- The field names and order of `JUMeasurements`.
- `JUMeasurements` is a size, then first and last baseline, both measured from the top.
- Frames have their origin at the top left.
- `topMargin(from:)` and `bottomMargin(from:)` give the space that puts a baseline at the dimension's distance
  from the edge; the "estimated" forms take the baseline from the font. Stack edges aligned to a baseline, the
  first-baseline placement and `VerticalStackLayout` use the same rule.
- The default rounding rule is upwards. Content size is Large and the storefront is the current locale.
- Fonts: the raw values of `JetFontTextStyle` are AppKit's text styles, so the system chooses sizes; the trait
  bits are NSFontDescriptor's. A `StaticDimension` grows with the point size of its style's font.
- Text: truncation at the tail, natural alignment, one line by default; no extra outsets for any language.
  The line count of a text is its height in whole line heights.
  A text of several lines is measured wrapped, also when its mode truncates, and no higher than its line
  limit; a limit of 0 is no limit.
- `CenteredThreeLineTextLayout` gives the primary text all lines but one and the secondary text the rest.
- A separator is 1 point thick and sits on the edge; its outset is room on the content's side.
- Recycled views are hidden, discarded ones leave their superview.
- Under 600 points is compact (whose width counts is said at `traitCollection` below). `JetTraitsViewController`
  compares traits after each layout, when its view appears and when its view's window is resized.
- `DiffableDataPresenter`'s two requirements (the names show only its `Section` and `Item` and that it is
  class-bound), and that a state path component is the item's lens. Both requirements have defaults: no content, no callback.
  A change sent while content is applied or an item is made is applied afterwards; repeated identifiers are
  left out.
- The loading screen is a spinner above the label. A view controller's reason for disappearing carries nothing.
- `setAutomationSemantics` is a stub: it keeps nothing, as JetEngine's semantics have no contents, and logs once.
- The content-unavailable screen's words ("This content could not be loaded.", "Retry") are our own.
- Children without height (stacks) or width (rows) take no spacing.
- `AspectRatio.horizontalFraction` is horizontal / vertical, `verticalFraction` the inverse.
- `Pin` puts the first child right after the second, centred on it vertically.
- GUESS: `traitCollection` is compact under 600 points. A view in a window takes the width of the window's content
  view, else its own; a window that of its content view; a controller that of its view, and without a loaded view it
  is regular and left to right. The layout direction is the view's.
- `measurementsWithFitting:in:` on a view and `traitCollection` on an `NSView` subclass are selectors that the App
  Store sent to Darling's JetUI and that it did not answer: guest runs of 2026-12-29 (b138 for the measuring
  selector, b137 for `traitCollection`). `traitCollection` on a window and a view controller is a GUESS by analogy.
- `measurements(fitting:in:)` on a view and `JetTraitsViewController.traitCollection` are `@objc open`, so that
  subclasses in other modules can override them.
- Raw values of the option sets.
- The argument labels of the enum cases with a payload (the names show that there is one, not which).

## Test
`tests/jetui_content.swift` checks the collection content and loading screen and needs JetEngine;
`tests/jetui_layout.swift` lays out boxes against this module and checks the frames; `tests/jetui_views.swift`
checks fonts, text, separators, reuse and the view controllers. On a Mac, compile
`src/JetUI.m` and `swift/*.swift` as the module JetUI (`-enable-library-evolution`), then each test against it.

## Types that PodcastsUI names

`swift/Podcasts.swift`: `LanguageAwareString`, from a name the Podcasts app's main executable imports from PodcastsUI. Its
members are ours.
