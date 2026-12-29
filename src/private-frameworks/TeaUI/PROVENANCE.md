# TeaUI provenance

A private framework of macOS for Mac Catalyst applications. No public documentation is known.

## Known

The names that applications import, with their mangled Swift signatures: `DebugDataSource` (an open root class with
`init()` and `add(_:_:)`, built with library evolution), `DebugModel` (the seven cases and their payload types), the
classes `TSAppMonitor`, `TUAssembly`, `TUKeyboardInputMonitor` and the constant
`TUDidFinishRestoringWindowsNotification`. No Apple binary, SDK header or interface file was used.

## Guesses

- `DebugDataSource` keeps the entries in the order they were added. It keeps them in the private property `_entries`.
  No menu shows them.
- Whether `DebugModel` has more cases on macOS is unknown.
- The methods of the three Objective-C classes are unknown; they answer any message with nothing and log it.
- The value of the notification name is its symbol's name. Nothing posts it.

## Missing

Applications import 163 other names from this framework (stock, weather and book applications among them), none of
which is there yet.
