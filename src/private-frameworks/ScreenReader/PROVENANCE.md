# ScreenReader.framework provenance

A private framework of macOS with two nested ones, `ScreenReaderOutput` and `BrailleTranslation`. Here they have the names that
VoiceOver Utility imports, without the three Swift ones, which the application may still miss (not tested). Names, kinds, lengths
of the texts, whether a guess is equal, and results were observed with `dlsym`, public types,
public functions and the public Objective-C runtime on macOS 26 (x86_64, hosted runner).

| Fact | Status |
|---|---|
| 12 classes and their superclasses, one of which the application does not import | names imported by the application or given by the runtime, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207) |
| Methods of the classes | not known: they log every message that `NSObject` does not have |
| 60 texts | guessed from the names; macOS only told that the guesses are equal, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207), [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706) |
| 13 texts, `NAME(...)` in `ScreenReader.m` | unknown, only the lengths were recorded, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207). One guess for `kSCROutputComponentSpeech` was not equal, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706). Here the texts are the names of the constants |
| The two intervals of `ScreenReaderOutput`, and 15 as the number of font sizes | measured, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706). The number was read as an `int`; `long` here is a guess |
| `SCRDisplayTextFontSizes` | the table of macOS was not read: its type and sizes are a guess |
| `SCRCGEventIsNumPadKey`: key codes 0 to 127, key up, mouse, no event, flags | measured, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706), [run 52153734257](https://github.com/cristim/darling/actions/runs/52153734257) |
| nil for nil and for an unknown key or command, from the three lookup functions | measured, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706) |
| `SCRBrailleCommandFamilies` and `SCRCustomCommandKeys` give ordered sets | measured, [run 52153734257](https://github.com/cristim/darling/actions/runs/52153734257). On macOS they have 3 and 6 strings, which are not known; here they are empty |
| `SCRCompareCommands` of two nil, `SCRCompareCommandFamilies` of two unknown strings: 0 | measured, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706), [run 52153734257](https://github.com/cristim/darling/actions/runs/52153734257). The order of known ones is not implemented. `SCRCompareCommands` of two unknown strings aborts on macOS, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706); here it gives 0 |
| `_SCROD_LOG` always gives the same log | measured, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706). The names of the log are a guess |
| `SCRDisplayTextFontIndexForFontSize` | a number, an object or nil as the argument crashes on macOS, [run 52154065427](https://github.com/cristim/darling/actions/runs/52154065427), so the argument is not known; here it logs |
| `SCRLocalizedStringForComposedCharacter` | a string or nil as the argument crashes on macOS, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706), [run 52153734257](https://github.com/cristim/darling/actions/runs/52153734257), so the argument is not known; here it logs and gives nil |
| `SCRBundleExtrasInitialize` | returns without arguments, [run 52153734257](https://github.com/cristim/darling/actions/runs/52153734257); here it only logs |
| `SCRHIDDetectionEnable`, `SCRHIDDetectionDisable`, `SCROPerformBraillePreferenceConversions` | only their existence is known, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207); here they log |
| Dylib versions `1.0.0`, 64-bit only | guess |
