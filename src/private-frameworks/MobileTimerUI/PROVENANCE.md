# MobileTimerUI.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52054267793](https://github.com/cristim/darling/actions/runs/52054267793),
[run 52055702641](https://github.com/cristim/darling/actions/runs/52055702641).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `MTUIDateLabel`, `MTUIBaseTableViewCell` | the measured superclasses of `MTUIDigitalClockLabel` and `MTUIChevronTableViewCell` |
| `MTUIIsPadIdiom`, `MTUIIsPhoneIdiom`, `MTUIIsVeryWidePhoneSize`, `MTUIShouldUseLargePadLayout` | macOS gave YES, NO, NO, NO on the runner, here they are constant |
| `MTUIMainScreenScale` | 2 on the runner; that it is the scale of `UIScreen.mainScreen` is inferred |
| `MTUIRoundToPixel` | measured from -1.3 to 1.3 with the scale 2 |
| `MTUILocationCoordinate2DMake` | measured with a longitude of 200, which stays |
| `+[UIColor mtui_tintColor]`, `+[UIColor mtui_backgroundColor]`, `+[UIColor mtui_cellSeparatorColor]`, `+[UIColor mtui_startResumeButtonTextColor]`, `+[UIColor mtui_startResumeButtonTintColor]`, `+[UIColor mtui_worldClockMapLandColor]`, `+[UIColor mtui_tertiaryTextColor]`, `+[UIColor mtui_primaryTextColor]` | selector names observed at runtime; `MobileTimerUI` ownership (inferred from `mtui_` prefix), category name, and system-color return values are unmeasured guesses |
| `-[UIFont mtui_fontByAddingTimeFontAttributes]` | selector name observed at runtime; `MobileTimerUI` ownership (inferred from `mtui_` prefix), category name, and returning `self` unchanged are unmeasured guesses |
| `-[UIView mtui_isRTL]` | selector name observed at runtime; `MobileTimerUI` ownership (inferred from `mtui_` prefix), category name, and checking `effectiveUserInterfaceLayoutDirection` are unmeasured guesses |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
