# Where the facts come from

No Apple binary, SDK header or Swift interface was read.

| What | Source |
| --- | --- |
| The types, initializers and modifiers | Apple's public documentation, and the names that applications import |
| Which settings of `MKMapView` a style, a mode, a limit, a position, a marker or an annotation stands for, and what a map does when its state changes | macOS 26.7.3: a program that shows a `Map` in a window and reads the public properties of the `MKMapView` inside. The same program gives the same lines with these sources in place of Apple's framework. |
| How tags, the ids of a `ForEach` and the type of the selection work together; when the map frames its content again; the color of a gradient; the environment of an annotation | macOS 26.7.3, separate programs of the same kind, and `tests/src/mapkit_swiftui.swift` |
| `MapStylePicker` (Mac Catalyst) | Only its names, from the symbols that applications import. It is not documented. |

Marked GUESS in the source: the room at the sides of automatic framing, the size of the area around a map item, the look of
shapes without a style, that a shape is above the roads by default, that any other style than a gradient looks like the first color in it,
and all of `MapStylePicker` but its names.
