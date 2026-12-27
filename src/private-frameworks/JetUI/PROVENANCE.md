# Where JetUI's names and behaviour come from

Apple publishes nothing about this private framework. No Apple binary was disassembled, dumped or listed.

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
- Import names show no Objective-C selectors: the `traitCollection` requirement of `JetTraitEnvironment`, and
  the properties and constructors of `JUTraitCollection`.
- The raw values of `JUTraitEnvironmentLayoutDirection` (those of UIKit's enum) and the whole of
  `JUUserInterfaceSizeClass`, its raw values included: no named symbol shows them.
- The field names and order of `JUMeasurements`.
- `JUMeasurements` is a size, then first and last baseline, both measured from the top.
- Frames have their origin at the top left.
- `topMargin(from:)` and `bottomMargin(from:)` give the space that puts a baseline at the dimension's distance
  from the edge; the "estimated" forms take the baseline from the font. Stack edges aligned to a baseline, the
  first-baseline placement and `VerticalStackLayout` use the same rule.
- The default rounding rule is upwards. Content size is Large and the storefront is the current locale.
- Children without height (stacks) or width (rows) take no spacing.
- `AspectRatio.horizontalFraction` is horizontal / vertical, `verticalFraction` the inverse.
- `Pin` puts the first child right after the second, centred on it vertically.
- Raw values of the option sets.
- The argument labels of the enum cases with a payload (the names show that there is one, not which).

## Test
`tests/jetui_layout.swift` lays out boxes against this module and checks the frames. On a Mac, compile
`src/JetUI.m` and `swift/*.swift` as the module JetUI (`-enable-library-evolution`), then the test against it.
