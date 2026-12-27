# ClassKit provenance

ClassKit for Podcasts, written from Apple's public documentation: <https://developer.apple.com/documentation/classkit>. No Apple header, disassembly or class listing was used. One probe in a Darling guest loaded the original library and read the two constants by name, and asked the runtime for the superclass of `CLSQuery`.

| Fact | Source |
|---|---|
| `CLSContext`, `CLSDataStore`, `CLSObject`, `CLSActivity`, `CLSActivityItem`: members, types, defaults and behaviour | the documentation pages of these classes and of their members |
| `CLSContextThumbnailMaximumAllowedDimension`, `CLSPredicateKeyPathParent`, `CLSQuery` exist | imports of Podcasts; also in the SDK's `ClassKit.tbd` |
| The dimension is 330, an integer | the documentation of `thumbnail` names 330 pixels as the maximum; the probe of the original library read 8 bytes that are the integer 330. GUESS: signed and 64 bits wide |
| The key path is `parent` | the name of the property; the probe of the original library found it equal |
| `CLSQuery`: superclass `NSObject`, and an unknown message is logged and returns zero | Darling's stub convention; on macOS the superclass is another class, not known here (the probe of the original library) |
| Versions 1.0.0 | GUESS; Darling's default |

Different from macOS:

- There is no Schoolwork: nothing is assigned, and nothing leaves the process. Contexts live in memory. The documentation of `CLSDataStoreDelegate` says that the data store may not keep them.
- The numbers of `CLSContextType` are not known, so the main context has the type 0.
- `progressReportingCapabilities` leaves out the duration that every context reports, because `CLSProgressReportingCapability` is not here. So are the other classes and constants that Podcasts does not import.
- `dateLastModified` changes with the type and the children of a context, not with every property.
- The limits for the size of a thumbnail and the length of a summary are not applied.
- GUESS: `addProgressRangeFromStart:toEnd:` makes the progress the largest end so far, and `removeContext:` also ends the activities of the context and makes it inactive.
- An error for a missing context or document has a domain of Darling.
- GUESS: an existing identifier or a loop in `addChildContext:` raises an exception, and completion handlers run on a global queue. The documentation does not say either.
