# AppSupportUI.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed from outside on macOS 26.7.3 (x86_64, hosted runners), for the AppKit copy and for the UIKit copy in
`/System/iOSSupport`: the views were given subviews of known sizes, and their frames were read.

- [run 52016925775](https://github.com/cristim/darling/actions/runs/52016925775): superclasses
- [run 52017779827](https://github.com/cristim/darling/actions/runs/52017779827): the four constants
- [run 52019400376](https://github.com/cristim/darling/actions/runs/52019400376): stack views, too little space, hidden views, defaults
- [run 52021445621](https://github.com/cristim/darling/actions/runs/52021445621), [run 52022783271](https://github.com/cristim/darling/actions/runs/52022783271): box views, margins, the base class, rows of a grid, flipped views
- [run 52023099842](https://github.com/cristim/darling/actions/runs/52023099842), [run 52023912294](https://github.com/cristim/darling/actions/runs/52023912294): rows and columns of a grid, alignment of single views
- [run 52023808839](https://github.com/cristim/darling/actions/runs/52023808839): the limits that the UIKit copy passes to `sizeThatFits:`, and its rounding
- [run 52028899802](https://github.com/cristim/darling/actions/runs/52028899802) (grid) and [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306) (layout), the tests: changes after the first layout, hidden rows and columns together, indexes that are too large, equal centering, proportional filling without sizes

The logs of two earlier runs of the last and the third point were deleted, because they also held texts of macOS.

| Fact | Status |
|---|---|
| Names of the classes and constants | from the import records |
| Values of the constants | measured in the AppKit copy: found with `dlsym`, read only after `getsectiondata` had placed them in `__TEXT,__const`. In the UIKit copy only `NUIContainerViewLengthUseDefault` was compared |
| The views answer the arranged-subview methods of `UIStackView`, with its values for axis, distribution and alignment | measured |
| Methods of the grid view | names tried on the model of `NSGridView` and `UIStackView`, kept where the view answered |
| Frames and own sizes of the cases in `tests/src/appsupportui_layout.m` and `tests/src/appsupportui_grid.m` | measured |
| The rules between those cases | inferred |
| A subclass of the base class needs `calculateArrangedSizeFittingSize:` and `layoutArrangedSubviewsInBounds:` | measured, its exceptions name them, [run 52052864306](https://github.com/cristim/darling/actions/runs/52052864306). The wording of the exceptions is Darling's own |
| Baseline alignments | treated as the edges, which is what views without text showed; views with text were not tried |
| Alignments of a grid that are set after a layout | macOS kept the old frames until the next layout; here they cause one |
| Own size of a container whose view changed without `invalidateIntrinsicContentSize` | macOS gave the old one, here it is the new one |
| Equal centering with spacing | inferred from the cases without spacing |
| Views archived in a nib | unknown, `initWithCoder:` makes a view without arranged views |
| Vertical alignment 6 of a grid | macOS put the second row at the top; not copied |
| `NUICollectionViewContainerCell` | only the class and its superclass |
| How the UIKit copy uses the height of views that wrap | measured for one case each of the test, [run 52026995931](https://github.com/cristim/darling/actions/runs/52026995931), [run 52028359911](https://github.com/cristim/darling/actions/runs/52028359911) |
| Dylib versions `1.0.0`, 64-bit only | guess |
