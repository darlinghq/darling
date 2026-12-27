# Mac Catalyst PaperKit provenance

| Fact | Rung | Source |
|---|---|---|
| Names and signatures of the types | 5 | Imports of the Journal executable |
| `TouchMode.selection` and `.drawing`, the empty `selectedMarkup` | 4 | Programs that use them compile and run on macOS 26.7.3 (Intel) |
| The delegate of the toolbar has two methods | - | Incomplete: the protocol of macOS requires more, seen when a class that has these two did not compile against it |
| When documents are equal; bounds, frame of the content, text; what a change moves; merging of copies | 4 | A program that uses the public API on macOS 26.7.3 (Intel) |
| Where a drawing is drawn, width of each ink, masks, nine colors in the dark style | 4 | The same program, from the pixels |
| Tips that are turned; the height of a point for inks other than the pen; thin lines of the monoline and the fountain pen | GUESS | Not measured |
| The screen uses the dark style too | GUESS | Not measured |
| First values of the editor and the toolbar, visible frame, calls to the editor's delegate for documents and frames | 4 | The same program |
| Content that is not in the document cannot be selected; which selections are reported | 4 | The same program |
| Content that is in the document can be selected by the application, and changes with the document | GUESS | Not measured |
| The toolbar calls its delegate only when the mode changes | GUESS | Not measured |
| Where the content is on the screen when the page does not start at zero | GUESS | Only the visible frame was measured |
| Which content stays when both copies were moved | GUESS | The one that was moved more often |
| Texture of inks | - | Left out |
| Saved form of a document | Own code | Not the format of macOS, which is not documented |
| Version `A` | 5 | The install name in the imports of the executable |
| Version `1.0.0` | GUESS | Darling's default |
