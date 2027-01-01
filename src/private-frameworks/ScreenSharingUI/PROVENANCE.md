# ScreenSharingUI.framework provenance

The 15 names that Screen Sharing imports from ScreenSharingUI, a framework inside ScreenSharing.framework, and what they need.

| Fact | Source |
|---|---|
| The names and signatures | the imports of Screen Sharing, demangled; all are also in the SDK's `ScreenSharingUI.tbd` |
| Install name, bundle version `A` | the SDK's `ScreenSharingUI.tbd` |
| `title` and `description` of the labels, `id` and `label` of an option, the two properties of the picker | the names in the `.tbd` |
| Built without library evolution, so the app depends on the layout of the types | the app imports the addressors of the labels and the type metadata itself |
| Sizes: quality 1 byte with two values, option 24, labels 32, picker 32 | a probe in a Darling guest, by the names of the types |
| Display types 1, 2 and 3 make the second quality, 0 and 4 the first; the second quality answers 1, the first 0 | the same probe, by the names that the app imports |
| Options for at most 1 display: type 1; for 0, 2 or 3: types 1 and 2 | the same probe |
| Order of the members of the labels, and that the first quality is the standard one | GUESS |
| `SSDisplayType` is 64 bits wide | the same probe: `ScreenSharingQuality(from:)` answers the standard quality for 0x100000001, and the pro one for 1 |
| `SSDisplayType` is an `unsigned long` | GUESS for being unsigned; its mangled name shows a C enumeration that is not an `NS_ENUM` |
| `SSDisplayConfiguration`: superclass `NSObject`, and an unknown message is logged and returns zero | GUESS; Darling's stub convention |
| All titles, labels and explanations | Own text |
| Version `1.0.0` | Darling's default |
