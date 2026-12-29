# HomeUI.framework provenance

A private framework of macOS. Here it has the 59 Objective-C and C names of the 107 that the Home application imports, in the
version for Mac Catalyst. Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26
(x86_64, hosted runner).

| Fact | Status |
|---|---|
| Names, kinds and superclasses of the classes | from the imported names, measured, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761). Not imported, only measured as superclasses: `HUItemTableOBWelcomeController`, `HUCollectionViewController`, `HUItemCollectionViewController`, `HUControllableItemCollectionViewController`, `HUTableViewController`, `HUItemTableViewController`, `HUIconCell` |
| `HFStaticItem` in Home, superclass of `HUInstructionsItem` | measured, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761) |
| Methods of the classes | not known: they log every message that their superclass does not have |
| Four texts | guessed from the names; macOS only told that the guesses are equal, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761), [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041) |
| `HUIsPhoneIdiom` | no, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041) |
| `HUImageNamed` | nil for an unknown name and for nil, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041). The images are missing |
| `HULocalizedString` | an unknown key gives itself, nil an empty text, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041). Translations are missing |
| `HUStringFromIncomingInvitationResponseControllerState` | a text for every number from 0 to 7, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041). Only lengths were recorded, the texts here are our own. Numbers above 7: guess |
| `HUViewSizeSubclassForViewSize` | all whole widths and heights from 0 to 3000, fractions of the width at its limits, and the widths -5, NaN and infinity, [run 52133042376](https://github.com/cristim/darling/actions/runs/52133042376). What the numbers mean is not known. Fractions of the height: guess |
| 48 Swift names | missing: they need Swift types of this framework and of HomeDataModel |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
