# MobileTimer.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52054267793](https://github.com/cristim/darling/actions/runs/52054267793),
[run 52054448597](https://github.com/cristim/darling/actions/runs/52054448597),
[run 52054865729](https://github.com/cristim/darling/actions/runs/52054865729),
[run 52055482420](https://github.com/cristim/darling/actions/runs/52055482420),
[run 52055702641](https://github.com/cristim/darling/actions/runs/52055702641).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of the four `MTTimerManager...` constants | guessed from their names; macOS only told whether a guess is equal, [run 52054267793](https://github.com/cristim/darling/actions/runs/52054267793) |
| Texts of the other 15 constants | unknown. They are not equal to our guesses, so here they are the names of the constants |
| `FormatTime` | the argument and the number of digits were measured, [run 52054448597](https://github.com/cristim/darling/actions/runs/52054448597); the text was only compared with guesses, for 16 times from 0.29 to 1e15 seconds, [run 52055482420](https://github.com/cristim/darling/actions/runs/52055482420) |
| `FormatTime` for negative times from -0.5 down, infinite and too large times and for what is no number | macOS gives texts that were equal to no guess; here they count as 0 |
| `DetailDateMaskToString` | macOS gave a text for each bit, a short one for all seven and an empty one for 0, [run 52054865729](https://github.com/cristim/darling/actions/runs/52054865729). The wording here is Darling's own. That bit 0 is Monday is inferred from the lengths of the texts |
| `DateMaskToString` | macOS gave the same lengths in [run 52054267793](https://github.com/cristim/darling/actions/runs/52054267793) but nil in [run 52054865729](https://github.com/cristim/darling/actions/runs/52054865729). The first run passed one argument, the second one set three, so there may be another argument. For Monday to Friday it was shorter than for four days, here five days are listed |
| `MTCurrentDateProvider` | measured: always the same block, which gives the current date |
| `MTLogForCategory` | measured: an own log for each of 0, 1, 2, 5 and 10. For -1, 15, 20 and 30 macOS gave an object that is no log, for 50 nil; here all numbers from 11 on and below 0 give nil. What they mean is unknown |
| `MTIdiomIpad`, `MTShouldHandleForBedtime` | macOS gave NO and YES on the runner, here they are constant |
| `ResetTimeFormatter` | returned on macOS; it does nothing here |
| `+[NSUserActivity mtUserActivityWithActivityType:title:]` | selector name observed at runtime; `MobileTimer` ownership (inferred from `mt` prefix), category name, and `NSUserActivity` setup are unmeasured guesses |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
