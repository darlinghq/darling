# DocumentCamera.framework provenance

| Fact | Rung | Source |
|---|---|---|
| Names of the three functions and two classes | 5 | Imports of the Notes executable |
| Results of the three functions for -1 to 10 | 4 | A program that calls them by name on macOS 26.7.3 (Intel) |
| Orientation numbering | 4 | The results fit the public `UIImageOrientation`; -1, 8, 9 and 10 act as up |
| Every other value outside 0 to 7 acts as up | GUESS | Inferred from those four |
| Functions take and return a `long` | GUESS | Fits the results above |
| Both classes derive from `NSObject` | 4 | The same program, through the Objective-C runtime |
| Versions `A` and `1.0.0` | GUESS | Darling's defaults |
| Unknown methods are logged and return zero | GUESS | Darling's convention (`<darling-stub-forwarding.h>`) |

On macOS `ICDocCamImageQuad` also conforms to `NSCopying` and `NSSecureCoding`. This framework does not claim that, because its instances hold nothing to copy or archive. The methods of both classes are unknown.
