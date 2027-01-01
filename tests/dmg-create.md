# Creating and changing disk images

`dmg-create.sh` checks `hdiutil create`, `convert`, writable `attach` and `detach`:

```sh
tests/dmg-create.sh
```

It needs a running Darling with the launcher under test first in `PATH`. It creates sparse, plain and sparse bundle
images, writes to them, attaches them again and compares the files.

## Observed on macOS 26.7.3 (25G342), x86_64

| Case | Result |
|------|--------|
| `create -size 2m -fs HFS+ out` | `out.dmg`, a bare disk of exactly 2 MiB with a GPT, volume name `untitled`; prints `created: <path>` |
| `create -type SPARSE -plist /tmp/x` | a property list: an array with the string `/tmp/x.sparseimage`; nothing on stderr |
| `create -srcfolder <dir> -fs HFS+ out` | UDZO (hdiutil(1)); the volume has the folder's name |
| `create -srcfolder <dir> -type SPARSE` | refused: `-type` works only without a source |
| the output exists | `hdiutil: create failed - File exists`, exit status 1 |
| `create -size 2m x.sparseimage` | `x.sparseimage.dmg`: the format's suffix is added to any other one |
| `verify` of a UDRW or sparse image | `has no checksum` |

Darling differs in these points: it makes HFS+ without `-fs`, accepts `-type` together with `-srcfolder`, and applies
the owners recorded in a writable volume.

Darling writes only to volumes that Darling wrote last. The last case sets `lastMountedVersion` to `10.0`, which
TN1150 gives for Mac OS X, instead of letting a Mac change the image.
