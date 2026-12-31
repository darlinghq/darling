# MapsSync.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior for the Objective-C stub classes was observed with `dlsym`, public types and the public Objective-C runtime on
macOS 26.7.3 (x86_64, hosted runner):
[run 52059600122](https://github.com/cristim/darling/actions/runs/52059600122),
[run 52060279524](https://github.com/cristim/darling/actions/runs/52060279524).

| Fact | Status |
|---|---|
| Names and superclasses of the `MS*` Objective-C classes | from the imported names, measured |
| Methods of the `MS*` Objective-C classes | unknown, they are stubs that log every message that their superclass does not have |
| Swift class, enum, method, property, and initializer signatures (`MapsSyncStore`, `MapsSyncKeyedStore`, `MapsSyncService`, `MapsSyncObject`, `MapsSyncRequest`, `MapsSyncQueryOptions`, `MapsSyncQueryPredicate`, `MapsSyncRange`, `MapsSyncDateRange`, `MapsSyncExpression`, `MapsSyncDictionaryQueryOptions`, `FavoriteItem`, `Collection`, `CollectionItem`, `CollectionPlaceItem`, `CollectionTransitItem`, `CuratedCollection`, `CachedCuratedCollection`, `UserRoute`, `VisitedLocation`, `Visit`, `CommunityID`, `CachedMapItemStorage`, `ServerEvaluationStatus`, and the 12 `*Request` subclasses) | demangled from the application import records |
| `MapsSyncStore.save` and `delete` throw `NSFeatureUnsupportedError`; fetches and counts find nothing; no delegate is called; predicates are never evaluated | guess (there is no database or CloudKit synchronization behind the framework) |
| `MapsSyncKeyedStore` keeps values in memory only; model object relations (contact handles, places, visits) are held on the objects | guess |
| `MapsSyncNSAttributeType`, `FavoriteItemType`, `CollectionPlaceItemType`, and `VisitClassification` enum/option cases | guess (rawValue widths inferred from Swift signatures) |
| `MapsSyncShim.h` minimal `GEOMapItem` protocol and `GEOMapItemStorage` forward declaration | guess (minimal type declarations matching the imported Swift manglings) |
| Dylib versions `1.0.0`, 64-bit only | guess |
