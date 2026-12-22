# Archive Utility

`src/ArchiveUtility` builds Archive Utility.app (installed as `/System/Library/CoreServices/Archive Utility.app`),
the application that expands and compresses archives. Like on macOS, no file manager unpacks anything itself: a double-click on an
archive goes through LaunchServices to the application that declares the archive's type, which here is Archive
Utility. It declares the zip, gzip, bzip2, tar (also gzip and bzip2 compressed), cpio, BinHex, StuffIt, MacBinary, xz,
7-Zip, RAR, LHA, cab, ARJ and Zoo types as `CFBundleDocumentTypes` of role Viewer; the first of them are system types
(declared by CoreTypes), the others it imports (`UTImportedTypeDeclarations`).

The expanding is done by XADMaster, the library of `unar` (`src/external/unar`, the private `XADMaster.framework`),
through `XADSimpleUnarchiver`; what a format stores (resource forks, Finder info, permissions) is kept as extended
attributes in the way `unar` does.

What it does for an archive (`AUExpander`):
- It expands into a work folder next to the archive and moves the result out. An archive with one top-level item gives
  that item in the archive's folder; one with several gives a folder named after the archive.
- A name that is taken gets " 2", " 3", … before the extension, as Archive Utility does on macOS (`unar` itself uses
  "-1").
- Archives inside (a tar inside a gzip) are expanded too; an archive that can't be expanded, is empty or needs a
  password nobody gives is an error and leaves nothing behind; stopping leaves nothing either.
- A progress window with Stop shows for an archive that takes longer than half a second; a password prompt for an
  encrypted archive; an alert for an error. The application quits once its archives are done when it was started for
  them; started on its own it stays, with File > Expand Archive… .

XADMaster only reads archives, so compressing (`AUCompressor`, started with `--compress <path>…`, which is how
Finder's Compress launches it) runs `ditto -c -k --sequesterRsrc` (with `--keepParent` for a folder), the command
`ditto(1)` gives for what the Finder's Compress makes; ditto writes the zip with libarchive. One item gives
"<name>.zip", several "Archive.zip" next to them, with " 2" when the name is taken. ditto takes one source, so several
items are first gathered in a hidden folder next to them as hard links (directories made again, symbolic links
recreated); a file system without hard links gets copies. A progress window with Stop shows after half a second, an
alert when compressing fails, and the application quits when done.

## Running the tests

`tests/archive-utility-fixtures/make-fixtures.py <dir>` writes the archives of the tests (zip, tar.gz, tar.bz2, gz and
two kinds of broken archive) with Python's standard library; the BinHex fixtures are those of `unar.sh`
(`tests/unar-fixtures`).

In-process tests, in the guest:
- `tests/src/archive_utility_expander.m <fixtures> <hqx fixtures> <new directory>`: the expander. The layout of one
  and of several top-level items, the " 2" names, tar.gz, tar.bz2, gz, the resource fork and Finder info of a BinHex
  file as attributes, the `__MACOSX` companion of a zip made on a Mac, garbage, an empty archive, a missing one,
  stopping, and no work folder left behind.
- `tests/src/archive_utility_routing.m <new directory>`: for a file of each type, the application LaunchServices
  opens it with (`LSCopyDefaultApplicationURLForURL`, `NSWorkspace`) is Archive Utility, and the type is an archive
  type.
- `tests/src/archive_utility_compressor.m <new directory>`: the compressor. The names, a file without its folder and
  a folder as a folder, Finder info and resource forks after expanding, symbolic links, the items left unchanged, and
  nothing left after a missing item or a stop.

`tests/archive-utility.sh` (needs a display of your own, see `finder-lib.sh`) opens archives with `open` in the
guest: a zip with one file, the same again (" 2"), a zip with several files, three archives at once (a folder, a
tar.gz and a BinHex file with Finder info and a resource fork), and a broken archive (an alert, nothing left); after
each it checks that the application quits. `tests/finder.sh`'s "double-click on an archive" case does the same from
Finder's window.

## Provenance

Public sources only: the XADMaster library and its documented API (`XADSimpleUnarchiver.h`), LaunchServices
documentation, and Apple's Archive Utility help for the user-visible behaviour (the layout of what is expanded, the
numbering of names). BinHex, ZIP, tar, gzip and bzip2 fixtures are written from the formats' public specifications.
