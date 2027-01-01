# HomeUI.framework provenance

A private framework of macOS. Here it has the 59 Objective-C and C names and the 48 Swift names of the 107 that the Home application imports, in the
version for Mac Catalyst. Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26
(x86_64, hosted runner).

| Fact | Status |
|---|---|
| Names, kinds and superclasses of the classes | from the imported names, measured, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761). Not imported, only measured as superclasses: `HUItemTableOBWelcomeController`, `HUCollectionViewController`, `HUItemCollectionViewController`, `HUControllableItemCollectionViewController`, `HUTableViewController`, `HUItemTableViewController`, `HUIconCell` |
| `HFStaticItem` in Home, superclass of `HUInstructionsItem` | measured, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761) |
| Methods of the classes | not known: they log every message that their superclass does not have |
| `-[HUWallpaperView initWithFrame:parentViewController:]` | the selector: our own stub logged it (`Stub called:`) when Home started in the app test `re1` of the integration build of 2027-01-01, with the macOS cache proven off. Argument types: guess from the name. The view, its colour and its text are our own; that Home leaves this area black without it is inferred, not seen on macOS |
| Four texts | guessed from the names; macOS only told that the guesses are equal, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761), [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041) |
| `HUIsPhoneIdiom` | no, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041) |
| `HUImageNamed` | nil for an unknown name and for nil, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041). The images are missing |
| `HULocalizedString` | an unknown key gives itself, nil an empty text, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041). Translations are missing |
| `HUStringFromIncomingInvitationResponseControllerState` | a text for every number from 0 to 7, [run 52132617041](https://github.com/cristim/darling/actions/runs/52132617041). Only lengths were recorded, the texts here are our own. Numbers above 7: guess |
| `HUViewSizeSubclassForViewSize` | all whole widths and heights from 0 to 3000, fractions of the width at its limits, and the widths -5, NaN and infinity, [run 52133042376](https://github.com/cristim/darling/actions/runs/52133042376). What the numbers mean is not known. Fractions of the height: guess |
| 48 Swift names: types, labels and result types | from the imported names, demangled with `swift-demangle`, [run 52165081243](https://github.com/cristim/darling/actions/runs/52165081243) |
| The Swift names are exported | a build of these sources with Xcode on x86_64 and arm64 (`nm`), and `dlsym` on x86_64 for Apple's library and ours, [run 52172281756](https://github.com/cristim/darling/actions/runs/52172281756). In the build of ours, an empty class stood in for `HUItemCollectionViewController`. The hosted build for Darling has them too, on x86_64 and arm64, [run 52174806124](https://github.com/cristim/darling/actions/runs/52174806124) |
| `HUDashboardContext`, `HUAccessoryControlsHelper`, `HUDashboardPresentationManager`, `HUActionSetAccessoryPickerViewController` | the Objective-C names of four Swift classes and their superclasses (`NSObject` for three, `HUItemCollectionViewController` for the picker), measured, [run 52165081243](https://github.com/cristim/darling/actions/runs/52165081243) |
| `DataModelAccessoryControlViewController` | macOS has more classes between it and `AccessoryControlViewController`, and a data model of HomeDataModel as argument, [run 52165081243](https://github.com/cristim/darling/actions/runs/52165081243). Here `AnyObject` is a placeholder |
| `DashboardPresentationManagerDelegate` | non-class-bound Swift protocol; inferred from `Home.app` passing a container on the stack (four words seen, the fifth follows from the Swift ABI) to `DashboardPresentationManager.delegate`'s setter at runtime, seen in the registers and call trace that our own crash handler printed when our setter crashed (the handler prints no code; not directly measured on macOS 26). `DashboardPresentationManager.delegate` is a non-storing stub: `set` logs and discards `newValue`, `get` logs and returns `nil` |
| `+[UIColor hf_keyColor]` | private category selector observed as unrecognized selector in Darling arm64 runtime run of macOS 26 binary (no shared cache; no disassembly, SDK header, `.swiftinterface`, or other restricted material used). Placement in `HomeUI` (vs `Home`) and value (`+[UIColor systemOrangeColor]`) are `GUESS` and not yet directly measured on macOS 26 |
| `ActionSetAccessoryPickerViewControllerDelegate` | whether it is an Objective-C protocol on macOS is not known |
| What the Swift types do | nothing, they log. Lists are empty, the failable `init` gives nil. Cases without imported names, stored values and defaults: guess |
| `StateSnapshot` of HomeDataModel | the type of the HomeDataModel module, which HomeUI is compiled against and does not link |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
