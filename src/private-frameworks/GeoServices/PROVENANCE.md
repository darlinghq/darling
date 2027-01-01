# GeoServices.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework (Maps, Clock,
FindMy, Journal and Weather). Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3
(x86_64, hosted runner). No headers, instruction listings, or method or instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the 327 classes, text of the strings with a measured value | measured, [run 52032006205](https://github.com/cristim/darling/actions/runs/52032006205) |
| `GEOAnalyticsPipelineStateData`, which GeoAnalytics uses, is in GeoServices and derives from `PBCodable` | measured, [run 52040297212](https://github.com/cristim/darling/actions/runs/52040297212) |
| Results of the functions in `GEOFunctions.m` | measured with chosen arguments, [run 52033251281](https://github.com/cristim/darling/actions/runs/52033251281), [run 52034123687](https://github.com/cristim/darling/actions/runs/52034123687), [run 52034988814](https://github.com/cristim/darling/actions/runs/52034988814), [run 52035198378](https://github.com/cristim/darling/actions/runs/52035198378); the cases in `tests/src/geoservices.m` again in [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306). The logs of the first runs were deleted, because they also held texts of macOS |
| Texts for errors, results of requests and unknown kinds of requests | Darling's own wording. Only which numbers have a text of their own was taken from macOS, [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306) |
| Their formulas and constants (sphere of 6367 km, meters per degree, 2^28 map points) | inferred: common formulas, chosen because they give the measured numbers |
| Their signatures | inferred from the names and confirmed by sensible results |
| Text for a duration that is not finite | macOS stops the program, here it is nil |
| Text for less than -1 day with hours and minutes | for some values macOS gives texts like `-2d 27h` (-1590 minutes), here it is `-1d 3h` |
| Text for 1000 days and more | macOS gives `11574d 2h`; Darling's formatter is expected to group the digits (`11,574d 2h`) |
| Text of durations in other languages than English and German | not measured; a comma between the units is removed as in English |
| Map rectangle of a region with NaN, or around a longitude over 180 or infinite | macOS gives parts of -1 or an empty rectangle; here NaN gives the null rectangle, the others an empty one |
| Values of the four constants in `__TEXT,__const` | measured, [run 52032933670](https://github.com/cristim/darling/actions/runs/52032933670): `dlsym`, `getsectiondata` to check the section, then the value |
| Strings under "GUESS" in `GEOConstants.m` | guess: the name itself, and `com.apple.Maps` for `MapsAppBundleId` |
| Contents and size of the settings (`GeoServicesConfig_*`, `MapsFeaturesConfig_*`) | unknown, two empty pointers |
| Request counter types | unknown, an empty list; that the three names are data is a guess, they lie in a part of the library that has code and constants |
| Instance variables `_good` and `_preferred` of `GEOComposedRouteLaneInfo` | from the imported names, their type is a guess |
| `GEOBaseMapItem`, `GEOComposedTransitBaseRouteSegment`, `GEOEnvironmentInfo`, `GEORouteBuilderBase` | measured as superclasses, their own superclass is a guess |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Fields of the protocol buffer messages | unknown: a message with content cannot be read (nil), writing logs that the fields are missing |
| Functions in `GEOStubs.m` | unknown, they log the call and return 0, nil or no place; features are off. The return types are guesses from the names |
| Five Swift names (`runWithTimeout`, `GEOCategoryTaxonomyMapper`) | names from import records; implementations are guesses (no Apple binary or header inspected) |
| Dylib versions `1.0.0`, 64-bit only | guess |
