# WeatherUI

A private framework of macOS for Mac Catalyst applications. No public documentation is known.

## Known

The Swift names Maps imports, whose mangled forms give the signatures: temperature text on
`Measurement<UnitTemperature>`, `AttributedString(markdown:fallback:)`, `Date.startOfDay` and
`formattedMonthDayYear(timeZone:)`, `WeatherCondition.conditionIcon(isDaylight:isFilled:forLightBackground:)`,
`WeatherConditionIcon.name` and `palette`, `Logger.subsystem` and `UIColor(hex:)`. Other names of the framework
are not provided.

No Apple binary, SDK header or interface file was used.

## Guesses

- Temperatures are whole degrees in Fahrenheit where the locale does not use the metric system, and Celsius otherwise.
  `formattedString()` adds "°F" or "°C"; `formattedDigitsOnlyString()` is the number alone.
- Markdown is parsed as inline markup that keeps whitespace, with extended attributes allowed. The fallback is used
  when that parse throws.
- The date is the locale's form of the `yMMMd` template.
- Symbol names are public SF Symbols; their assignment to conditions and to the day, night and filled variants is ours.
- The palette colours, their order and the darker set for light backgrounds are ours.
- The logging subsystem is "com.apple.WeatherUI".
- `UIColor(hex:)` reads RGB, RRGGBB and RRGGBBAA, and gives transparent black for anything else.
