# AnnotationKit.framework Clean-Room Provenance

A minimal private framework: the annotation controller of a PDFKit document and its toolbar views. Of the tools only
highlight, underline and strikethrough of selected words work, as PDF annotations made with PDFKit's public API. It draws,
saves and edits no annotations itself.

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
| A markup command makes one annotation per selected line, of the PDF subtype Highlight, Underline or StrikeOut | PDF | PDF 32000-1 12.5.6.10 and the public PDFKit headers |
| Which view's selection is marked, the colors, clearing the selection, the menu's three commands and the tags 764051 and 764052 | GUESS | Darling's own. The delegate is not told, so nothing is saved |
| Key-value observing of `currentPageIndex` | GUESS | Not recorded |
| `beginLogging:documentType:` and `setAuthor:` do nothing | GUESS | Darling gathers no statistics; giving the author to new annotations is not implemented |
| `setAvailableHeadroom:` | 5 | The message an application sends the controller (stub log of a Darling run) |
| Its argument is a `CGFloat`; accepted, no effect | GUESS | As NSScreen's headroom values |

Only Preview's import table was read (names); nothing was disassembled, and no class dump or SDK header was read.
