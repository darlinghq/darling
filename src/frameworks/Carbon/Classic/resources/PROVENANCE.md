# Provenance of ClassicSystem.rsrc

This directory is plan task T8a: the Darling-authored System resource file and the tests that read it. Putting the file
after the application in the resource chain at run time (the launcher) is L5's work, and running the test in CI is
E5's.

The Rez sources here are Darling's own work. No Apple System file, no Apple resource, no Apple header (Universal
Interfaces), no ROM listing or leaked source was used or opened, and no value was copied from an Apple binary.
Everything below comes from one of two places:

- **IM**: a public Apple document: Inside Macintosh (Volume I; Macintosh Toolbox Essentials; Text; Imaging With
  QuickDraw) and Macintosh Technical Note 178, fetched from `developer.apple.com/library/archive/`. The page is cited.
- **Own**: Darling's design where IM gives no value. Each such choice is listed here so a reviewer can override it, and
  is marked GUESS when a classic application could notice a different value.

The test (`tests/classic_system_test.py`) reads the built file with its own reader and compares every resource with the
values written out again from the cited IM passage or the formula in the .r file.

**Attributes**: every resource has attributes 0: not purgeable, not in the system heap, not locked, no changed or
protected bits. The launcher must not rely on any of them.

## Resources

| Type, ID | File | Format from | Values from |
|---|---|---|---|
| `PAT#` 0 | Patterns.r | IM I, p. I-476 (list = 2-byte count + 8 bytes each); ID 0 = `sysPatListID`, p. I-473 | Own (PAT-1) |

## Own choices and GUESS rows

- **PAT-1 (GUESS)**: IM prints the System file's pattern list only as a picture (IM I, Figure 3, p. I-473), and states
  neither the count nor the bit patterns. The 38 patterns are generated from formulas (a 4 by 4 ordered dither at 17
  levels, 4 horizontal and 4 vertical line sets, 8 diagonals, 2 grids, squares, dots, bricks); the count 38 and the
  order are Darling's. An application that indexes the list (a paint program, `GetIndPattern(p, sysPatListID, n)`)
  gets a plausible pattern for every n from 1 to 38 but not Apple's picture. The five QuickDraw globals (`white`,
  `ltGray`, `gray`, `dkGray`, `black`, IM Imaging With QuickDraw, Basic QuickDraw, Table 2-1, p. 2-36) are not in this
  list; they are the Carbon QuickDraw's business.

## Not provided

- **STR-1**: no `STR#` system strings. Inside Macintosh documents the `STR#` format and `GetIndString` but gives no ID or
  meaning for a System file string list, so any ID here would be invented; a string an application reads through
  an ID of its own (its resources come first in the chain) is unaffected. Add rows here when a traced application
  asks for one (the R1 trap log, rung 4).
- `ICN#`, `SICN` (see ICON-1), `FOND`/`NFNT` fonts, `WDEF`/`MDEF`/`CDEF`/`LDEF`/`PACK`/`snd ` code and sound
  resources, `itlb`, `itlc`, `itlm`, `kcs#`: not in this batch; Darling's Carbon supplies the code behind most of them.
