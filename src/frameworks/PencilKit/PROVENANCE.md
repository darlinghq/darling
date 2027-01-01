# PencilKit.framework provenance

| Fact | Rung | Source |
|---|---|---|
| Name of the class `PKMetalUtility` | 5 | Imports of the Notes executable |
| Selector `isMetalAvailable` | 4 | Sent by Notes to a logging placeholder in a Darling guest |
| It is a class method that returns `BOOL`, and there is no instance method of that name | 4 | A program that looks the selector up through the Objective-C runtime on macOS 26.7.3 (Intel) |
| The class derives from `NSObject` | 4 | The same kind of program |
| It returns `YES` where `MTLCreateSystemDefaultDevice()` returns a device | 4 | The same program |
| It returns `NO` where there is no device | GUESS | From the name; no Mac without a device was measured |
| Selector `setEnableDrawingAttachmentViews:` of `NSTextView` | 4 | The "unrecognized selector" exception in a Darling guest |
| `enableDrawingAttachmentViews`, the types of the setter, the first value and the shared storage | 4 | A program that calls the methods by name on macOS 26.7.3 (Intel) |
| Effect of that value on drawing | - | Not measured; the value is stored only |
| Classes, methods and Swift types of the drawing model | Public documentation | Apple's PencilKit reference |
| A stroke path is a uniform cubic B-spline | Public documentation | The same |
| Names of the ink type constants | 5 | Imports of the Freeform executable |
| Name of `PKImageRenderer` | 5 | Imports of the Freeform executable |
| Names of the Swift symbols | 5 | Imports of the Freeform executable |
| Raw values and widths of the ink types, `com.apple.drawing` | 4 | A program that uses the public API on macOS 26.7.3 (Intel) |
| Limits of stroke points, steps along a path | 4 | The same program |
| Bounds of strokes, ranges of masked strokes | 4 | The same program |
| When drawings are equal | 4 | The same program |
| Saved form of a drawing | Own code | Not the format of macOS, which is not documented |
| Methods of `PKImageRenderer` | GUESS | Unknown; logged, and return zero (`<darling-stub-forwarding.h>`) |
| Inks of equal colors in two color spaces are equal; an archive without a color gives an error | 4 | A program that uses the public API on macOS 26.7.3 (Intel) |
| In the Mac Catalyst framework an ink settles the style of a system color when it is made | 4 | The same program; not measured for AppKit |
| Names `PKToolPicker` and `PKScribbleInteraction` in the Mac Catalyst framework | 5 | Imports of the Journal and Voice Memos executables |
| Methods of the tool picker, the eraser and the lasso | Public documentation | Apple's PencilKit reference |
| First state of the tool picker, and when its observers hear of the tool and the ruler | 4 | A Mac Catalyst program that uses the public API on macOS 26.7.3 (Intel) |
| The picker is visible while its responder is the first responder | Public documentation | Not measured. Observers do not hear of a later change of the first responder |
| `PKScribbleInteraction` is an `NSObject` and a `UIInteraction` | 4 | A program that looks the class up by name on macOS 26.7.3 (Intel) |
| Further methods of `PKScribbleInteraction` | - | Not known; none are there |
| Versions `A` and `1.0.0` | GUESS | Darling's defaults |
