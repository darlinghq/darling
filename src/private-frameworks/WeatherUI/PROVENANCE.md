# WeatherUI

A private framework of macOS for Mac Catalyst applications. No public documentation is known.

## Known

Only the import table of Maps was read, nothing else of it. The Swift names it imports, whose mangled forms give
the signatures: temperature text on `Measurement<UnitTemperature>`, `AttributedString(markdown:fallback:)`,
`Date.startOfDay` and `formattedMonthDayYear(timeZone:)`,
`WeatherCondition.conditionIcon(isDaylight:isFilled:forLightBackground:)`, `WeatherConditionIcon.name` and
`palette`, `Logger.subsystem` and `UIColor(hex:)`. Other names of the framework are not provided.

No other Apple binary, SDK header or interface file was used.

## Guesses

- Temperatures are whole degrees. The unit is the user default AppleTemperatureUnit if it is "Celsius" or
  "Fahrenheit", else Fahrenheit in the regions US, PR, BS, KY and PW and Celsius elsewhere. These are the regions of
  Darling's `MeasurementFormatter`, but a locale without a region (plain "en") gives Celsius here, while that
  formatter would choose Fahrenheit. `formattedString()` is the formatter's short form;
  `formattedDigitsOnlyString()` is the number alone.
- Markdown is parsed as inline markup that keeps whitespace, with extended attributes allowed. The fallback is used
  when that parse throws.
- `startOfDay` is the day of the current calendar and time zone. The date text is the locale's form of the `yMMMd`
  template.
- The symbol names are meant to be SF Symbols names and were not checked against Apple's documentation. Their
  assignment to conditions and to the day, night and filled variants is ours.
- The palette colours, their order and the darker set for light backgrounds are ours.
- The logging subsystem is "com.apple.WeatherUI".
- `UIColor(hex:)` reads RGB, RGBA, RRGGBB and RRGGBBAA, and gives opaque black for anything else, as NewsFeed's does.
