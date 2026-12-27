# UIKit nib and storyboard fixtures

Compiled Interface Builder files for the UIKit nib and storyboard tests
(`tests/src/uikit_nib_storyboard_*.m`).

The sources in `src/` were written by hand for these tests.  The compiled
files next to them are ibtool's output for those sources, produced on a Mac
and copied back unchanged:

- macOS 27.3 (26C62), arm64; Xcode ibtool 27.3 (bundle version 25509).
- Mac Catalyst (`*.nib`, `*.storyboardc`):

      ibtool --target-device mac --target-device ipad --platform macosx \
             --minimum-deployment-target 15.0 --compile OUT SOURCE

  The same sources compiled for iOS (`--target-device iphone
  --target-device ipad --minimum-deployment-target 15.0`) gave
  byte-identical files, so only one set is kept.
- `Views-ios12.nib` is `src/Views.xib` compiled for iOS with
  `--minimum-deployment-target 12.0`: ibtool then writes a nib directory
  holding `objects-14.0+.nib` and `runtime.nib` instead of a single file.

What the sources contain:

- `Views.xib`: a File's Owner (`NibOwner`) with outlets, an outlet collection
  and actions; a view holding most standard views and controls, auto layout
  constraints, a tap recognizer, a custom view with user defined runtime
  attributes of every type, a custom object and an external object.
- `Cells.xib`: a table view cell and a collection view cell of custom classes
  with reuse identifiers.
- `Bars.xib`: navigation bar and item, toolbar, tab bar, search bar, visual
  effect view, picker, the other gesture recognizers and a window.
- `Main.storyboard`: a navigation controller with a table view controller
  (prototype cells; show, show detail, present modally, popover, custom and
  manual segues), a detail controller with an unwind segue, a modal
  controller and a container view with an embed segue.
- `Containers.storyboard`: a tab bar controller (a collection view controller
  with a flow layout and a prototype cell, and a storyboard reference to
  `Main`) and a split view controller.
- `Launch.storyboard`: a launch screen.

`Modern.nib` and `Static.storyboardc` were compiled from `src/Modern.xib` and
`src/Static.storyboard` with ibtool from Xcode 26.5 (17F42) on macOS 26.7.3,
with the Mac Catalyst command line above:

- `Modern.xib`: a dynamic text style font, a button configuration, a button
  with a menu, accessibility values, a stack view, a date picker, a text view
  and constraints with a multiplier, priority and identifier.
- `Static.storyboard`: a table view controller with static cells in two
  sections, a navigation item with a prompt and large title, and toolbar
  items.
- `Layout.xib` (`Layout.nib`): a scroll view with constraints to its content
  and frame layout guides, a size class variation and a label.
- `Variations.xib` (`Variations.nib`, same ibtool and command line, Xcode
  26.5 on macOS 26.7.3): size class variations of a font, colours, hidden, a
  stack view's axis and spacing, a constraint constant and installed
  subviews and constraints.
- `Legacy.storyboard` (`Legacy.storyboardc`): a view controller without safe
  area layout guides, with constraints to its top and bottom layout guides.
