# AMPLibrary.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 4 `NSString` constants, and minimal catch-all forwarding for 30 classes only, not AMPLibrary functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `AMPLibrary` | Rung 5 | The SDK's `AMPLibrary.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; the SDK's `AMPLibrary.tbd` gives 0 for both, so a program linked against it accepts this library |
| Bundle version `A` | Rung 5 | The install name in the SDK's `AMPLibrary.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 64 exported symbol names (30 classes, 30 metaclasses, 4 `NSString` constants, 0 ivars) | Rung 5 | All names in the SDK's `AMPLibrary.tbd` |
| Values of 4 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclass `NSObject` of 21 classes; `AMPLFrameworkClient` derives from `AMPLClient`, `AMPLMediaAppClient` derives from `AMPLClient`, `AMPLSharingClient` derives from `AMPLClient`, `AMPLibModelAlbumKind` derives from `AMPLibModelKind`, `AMPLibModelArtistKind` derives from `AMPLibModelKind`, `AMPLibModelGenreKind` derives from `AMPLibModelKind`, `AMPLibModelPlaylistEntryKind` derives from `AMPLibModelKind`, `AMPLibModelPlaylistKind` derives from `AMPLibModelKind`, `AMPLibModelSongKind` derives from `AMPLibModelKind` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `184` bytes across the 30 classes; 24 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 30 classes remain unknown.
