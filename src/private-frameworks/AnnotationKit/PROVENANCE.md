# AnnotationKit.framework Clean-Room Provenance

A minimal private framework: the annotation controller of a PDFKit document and its toolbar views. It draws, stores and
edits no annotations.

| Fact | Rung | Source |
|---|---|---|
| The exported class and constant names | 5 | Import table of an application that links the framework (names only) |
| The selectors of `AKController` and `AKModelController` | 4, 5 | Messages received by a logging stand-in object of Darling's own |
| Method type encodings; the class of `modelController` and of its elements; one element per page; `currentPageIndex` follows the view | 4 | Values recorded through `-[PDFDocument akController]` on macOS 26.7.3, https://github.com/cristim/darling/actions/runs/51984602547 |
| A document has no controller before `+[PDFView EnableAnnotationKit]` or without a view; then the same one a second later, and still one after the view gave the document up | 4 | Recorded on macOS 26.7.3, https://github.com/cristim/darling/actions/runs/51979310697 |
| Toolbar views: classes, order, hidden state, which controls have a tool tip and an accessibility label, tags, target and action, segment widths, tracking mode, menu, which types answer `nil` or a new view | 4 | The same recording |
| Value of every string constant | GUESS | Its own name |
| `NSObject` as superclass of every class | GUESS | No source says otherwise |
| Frames | 4, deliberately different | Recorded (`{{0,0},{0,0}}`); Darling uses its own, because there are no images |
| Tool tips, accessibility labels and button titles | none | Darling's own wording |
| Menu item, what a click does, one view per type and style | GUESS | Not recorded. Styles 1 to 3 were recorded for types 0 to 12 only |
| The transparent first button and the `NSButtonCell` of the plain control | GUESS | Only their place, class and values were recorded |
| Key-value observing of `currentPageIndex` | GUESS | Not recorded |
| `beginLogging:documentType:` and `setAuthor:` do nothing | GUESS | Darling has nothing for them to act on |
| `setAvailableHeadroom:` | 5 | The message an application sends the controller (stub log of a Darling run) |
| Its argument is a `CGFloat`; accepted, no effect | GUESS | As NSScreen's headroom values |

Only Preview's import table was read (names); nothing was disassembled, and no class dump or SDK header was read.
