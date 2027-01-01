# MapsSuggestions.framework provenance

There is no public documentation. The names come from the import records of Maps. Behavior was observed with `dlsym`, public types
and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner, English). No headers, instruction listings, or method or
instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the 30 classes and of the three others | measured, [run 52041205708](https://github.com/cristim/darling/actions/runs/52041205708); those of the 30 classes again in [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306). The log for the three others was deleted, because it also held texts of macOS |
| Results of the functions that are not stubs | measured with chosen arguments, [run 52042655229](https://github.com/cristim/darling/actions/runs/52042655229); the cases in `tests/src/mapssuggestions.m` again in [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306). The logs of the first runs were deleted, because they also held texts of macOS |
| Wording: titles, labels, short texts, the text between two parts of a subtitle, and the texts for no place and no location | Darling's own. For which types and arguments there is a text was measured, [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306) |
| The same calls to the functions that are not stubs, built on the Mac | gave the same results as macOS before Darling got its own wording, [run 52043583765](https://github.com/cristim/darling/actions/runs/52043583765) |
| Their signatures | inferred from the names and confirmed by sensible results; type numbers have 64 bits, which was measured in one of the runs whose logs were deleted |
| Texts in other languages | not measured, here they are always English |
| Text for `MapsSuggestionsSufficientVisitsMessageString` | was the same for all numbers that were tried |
| Calendar of `MapsSuggestionsIsSameDayOfYear` | measured with the Gregorian calendar; that it is the current one is a guess |
| Other sources of `MapsSuggestionsCurrentBestLocation` than the most recent location | none was seen; there may be one |
| Hidden and locked applications, coarse location | macOS gave NO on the runner, here it is always NO |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Contents and size of the settings (`GEOConfig...`) | unknown, two empty pointers |
| Functions for entries, visits and map items | gave nil or NO for nil on macOS; for an object they are unknown. They log the call and return nil or NO |
| `MapsSuggestionsTransportModeForOriginAndDestination`, `...DebugPanelSetting` | gave 4 and 1 in every try; they log the call and return that |
| `MapsSuggestionsDistanceBetweenEntries`, `MapsSuggestionsDistanceFromHereToEntry` | unknown: with nil macOS returned leftover memory. They log the call and return NaN |
| `MapsSuggestionsShortcutTypeStyleAttributes` | macOS returns a `GEOFeatureStyleAttributes`; here it logs the call and returns nil |
| `CLLocationFromGEOLocation` | returns an empty location for nil, as macOS does; for an object it is unknown, it logs the call and returns nil |
| `MapsSuggestionsShortcutSplit`, `MapsSuggestionsShortcutUniqueIdentifier`, `MapsSuggestionsLogPredictedTransportMode` | unknown, they log the call and return nil |
| Five Swift names of the property wrapper `MapsSuggestionsThreadSafe` | names from Maps import records; lock-backed implementation is a guess (no Apple binary or header inspected) |
| Dylib versions `1.0.0`, 64-bit only | guess |
