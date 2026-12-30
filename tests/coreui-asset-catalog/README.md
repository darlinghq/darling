# CoreUI asset catalog fixtures

Compiled asset catalogs and a nib for the asset catalog tests
(`tests/src/coreui_asset_catalog.m`, `tests/src/appkit_asset_catalog_mac.m`,
`tests/src/uikit_asset_catalog.m`, `tests/src/uikit_asset_catalog_swift.swift`).

The sources in `src/` were written for these tests: `make-xcassets.py`
writes `CoreUITest.xcassets` (every image is a solid square whose colour
tells which variant was chosen), and `CatalogViews.xib` was written by hand.
The compiled files are actool's and ibtool's output for those sources,
produced on a Mac and copied back unchanged:

- macOS 26.7.3, x86_64; Xcode 26.5 (17F42).
- `Assets-mac.car` (AppKit; for this deployment target actool packs the
  small images into palette images and the template image into a "deepmap"
  gray image):

      actool --compile OUT --platform macosx \
             --minimum-deployment-target 10.14 CoreUITest.xcassets

- `Assets-catalyst.car` (Mac Catalyst; packed images in "deepmap2"):

      actool --compile OUT --platform macosx --minimum-deployment-target 14.0 \
             --target-device mac --ui-framework-family uikit CoreUITest.xcassets

- `CatalogViews.nib` (Mac Catalyst):

      ibtool --target-device mac --target-device ipad --platform macosx \
             --minimum-deployment-target 15.0 --compile OUT src/CatalogViews.xib

What the catalog contains:

- `PairColor`: red for any appearance, blue for dark.
- `PlainColor`: sRGB (0, 0.5, 0) with alpha 0.75, no dark value.
- `GrayColor`: gray gamma 2.2 white 0.25.
- `Scales`: 4 point image, red at 1x, green at 2x, blue at 3x (actool keeps
  only 1x and 2x for the Mac).
- `Mood`: yellow for any appearance, magenta for dark, 1x and 2x.
- `Vector`: a 10 point cyan PDF that keeps its vector data.
- `Mask`: a black 6 point template image, 1x and 2x.
- `Blob`: a data set, `{"darling": "coreui"}` as `public.json`.
- `Packed`: a data set of 6000 lines that actool stores LZFSE compressed
  (compression type "lossless").

`CatalogViews.xib` holds a view whose background is `PairColor`, an image
view showing `Mood` and a label whose text colour is `PlainColor`.
