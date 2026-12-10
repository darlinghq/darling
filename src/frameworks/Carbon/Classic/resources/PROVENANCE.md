# Provenance of ClassicSystem.rsrc

This directory holds the Darling-authored System resource file and the tests that read it. The .r files are the source;
`rsrc_compile.py` (Python 3, tested by `tests/rsrc_compile_test.py`) compiles the small subset of the Rez language they use
(`data 'TYPE' (ID, "name") { $"hex" };` with comments), and nothing is downloaded or needs Boost.Wave or bison. The build
installs `ClassicSystem.rsrc` to the Carbon framework's Resources directory in the prefix
(`/System/Library/Frameworks/Carbon.framework/Versions/A/Resources/ClassicSystem.rsrc` in the guest). The classic launcher
(LaunchCFMApp, `cfm_system_resources_open`) opens it read-only as a data fork resource file before the application's own
file, for PowerPC and 68k applications alike: a newly opened file goes on top of the chain, so the application's file is
above it and wins, and the application's file is the current resource file (`CurResFile`, `Get1Resource`), which the
System file never is. A Carbon (Mach-O) process has no System file and does not get these resources.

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
| `CURS` 1 to 4 | Cursors.r | IM I, p. I-476 (32 + 32 + 4 bytes); data, mask and hot spot semantics pp. I-146 to I-147 | IDs: IM Toolbox Essentials, Event Manager, p. 2-63. Images and hot spots: own (CURS-1) |
| `ICON` 0 to 2 | Icons.r | IM Toolbox Essentials, Finder Interface, Figure 7-23, p. 7-65 (128 bytes) | IDs: IM Toolbox Essentials, Dialog Manager, pp. 6-109, 6-111. Images: own (ICON-1) |
| `KCHR` 0 | Keyboard.r | IM Text, App. C, pp. C-18 to C-21 (Figure C-6) | Key codes: IM Text Figures C-1 and C-2 (p. C-5). Characters: IM Text Tables A-1 to A-3 (pp. A-6 to A-16), TextEdit Listing 2-6 (p. 2-38). Rules: IM Text pp. A-19, C-24. The rest is own (KCHR-1 to KCHR-5) |
| `itl0` 0, `itl1` 0 | NumberAndDate.r | IM Text, App. B, pp. B-22 to B-32 (Intl0Rec, Intl1Rec) | U.S. conventions IM states (pp. B-22, B-24 to B-28, B-31); region code IM Script Manager p. 6-57; the rest own (ITL-1) |
| `itl2` 0 | StringManipulation.r | IM Text, App. B, pp. B-34 to B-47 (header Figure B-4, NBreakTable) | Hooks: Technical Note 178. Classes and states: IM Text Tables B-6, B-7, Figure B-11 (pp. B-48 to B-50). The rest own (ITL-2) |
| `itl4` 0 | Tokens.r | IM Text, App. B, pp. B-50 to B-58 | Token codes: IM Script Manager pp. 6-58 to 6-61; number parts: IM Text Utilities pp. 5-41 to 5-43; the rest own (ITL-3 to ITL-5) |
| `DLOG` -3999, -4000 | Dialogs.r | IM Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources" (boundsRect, procID, visible, goAway, refCon, item list ID, title Pascal string) | IDs: IM Files, "Standard File Package" (putDlgID = -3999 for SFPutFile, getDlgID = -4000 for SFGetFile). Rectangles, procID and the rest: own (DLOG-1) |

## Own choices and GUESS rows

- **PAT-1 (GUESS)**: IM prints the System file's pattern list only as a picture (IM I, Figure 3, p. I-473), and states
  neither the count nor the bit patterns. The 38 patterns are generated from formulas (a 4 by 4 ordered dither at 17
  levels, 4 horizontal and 4 vertical line sets, 8 diagonals, 2 grids, squares, dots, bricks); the count 38 and the
  order are Darling's. An application that indexes the list (a paint program, `GetIndPattern(p, sysPatListID, n)`)
  gets a plausible pattern for every n from 1 to 38 but not Apple's picture. The five QuickDraw globals (`white`,
  `ltGray`, `gray`, `dkGray`, `black`, IM Imaging With QuickDraw, Basic QuickDraw, Table 2-1, p. 2-36) are not in this
  list; they are the Carbon QuickDraw's business.
- **CURS-1 (own)**: the four images are Darling's drawings (IM shows the standard cursors only as pictures): a 2-pixel
  I-beam with serifs, a 1-pixel crosshair, a thick plus, a wristwatch. IM p. I-147 gives hot spots only for the sample
  cursors in its Figure 9 (the centre (8,8) for a plus sign), so the hot spots are the centre of each drawing: (8,8)
  for the I-beam, plus and watch, (7,7) for the crosshair (the pixel where its lines cross). The masks are the images
  grown by one pixel (the watch mask is also filled), which gives a white outline.
- **CURS-2 (not provided)**: the `arrow` cursor is the QuickDraw global `arrow`, not a resource; no `CURS` 0 or
  other IDs (the Finder's and Mac OS 8's `acur`/`crsr` cursors) are defined.
- **ICON-1 (own)**: IM says the Dialog Manager draws the standard stop, note and caution icons from the System file
  as `ICON` resources with IDs 0, 1 and 2 (pp. 6-109, 6-111), so those are the resources provided, not `ICN#` or `SICN`
  (the task text named `ICN#`; IM uses `ICN#` only for Finder icon families, Figure 7-17 p. 7-65, and gives no
  alert role to `SICN`). The three 32 by 32 images are Darling's drawings: a no-entry sign (an octagon with a white
  bar), a speech balloon with an "i", and a warning triangle with an exclamation mark. They share no pixels with
  Apple's icons by design; an application that compares them with Apple's pictures would notice.
- **KCHR-1 (own)**: the six tables (plain, Shift, Caps Lock, Option, Option-Shift, Control) and the mapping from
  the modifier byte to a table are Darling's. The precedence is: Command (with any other modifier) uses the plain
  table; else Control; else Option with Shift (table 4) or without (table 3); else Shift; else Caps Lock; else plain.
  IM fixes that Shift and Caps Lock are ignored with Command and that Option-Caps Lock equals Option (p. A-19). That
  Command-Option and Command-Control also give the plain character is a GUESS. The trade-off: the dead keys stay dead keys
  only on Option without Command, and Command-Option-P gives `p`, not the pi character. IM Text p. C-24 only advises
  an application that shows Command-Option-P in a menu to use the virtual key code from the event, and says nothing
  about which table Command-Option selects, so an application with pi as a menu key must check the virtual key code, as
  C-24 advises. The right-hand Shift, Option and Control bits (Table C-2) act as the left-hand ones. Control, with
  or without Shift, gives a letter's ASCII control code ($01 to $1A) and every other key its plain character.
- **KCHR-2 (GUESS)**: the Option layer is a fallback, not Apple's. IM names one Option character in text, Option-P
  giving the pi character (p. C-24), which is included, and the dead keys and Option-space (the non-breaking space,
  $CA, Table A-3). The documents used here give no other Option assignment by key (Figure A-1 shows the character set,
  not which key makes which character), so every other key gives its plain character with Option and its shifted
  character with Option-Shift (an application that lets the user type the section sign or the degree sign gets a
  letter instead). Keys that are not text (arrows, Return, Tab, Delete, Escape, Function keys) give their normal code.
- **KCHR-3 (own, partly IM)**: the five dead keys are Option-E (acute) and Option-I (circumflex), which IM names
  (pp. C-20, C-21, A-19), plus Option-` (grave), Option-U (diaeresis) and Option-N (tilde), which are Darling's
  choice: IM says only that every accented form in the Standard Roman set can be typed with dead keys (p. A-19).
  Completions are the Standard Roman letters that carry the accent (Table A-3, names such as LATIN SMALL LETTER A
  ACUTE: 10 for acute, circumflex and grave, 12 for diaeresis, 6 for tilde, each plus a space); the no-match and
  space result is the spacing accent from Table A-3 ($AB, $F6, $60, $AC, $F7), which is what IM says (p. A-19:
  "real" accent characters).
- **KCHR-4 (GUESS)**: Figure C-6 shows the no-match character as two 1-byte cells and the KeyTranslate result as
  two character bytes (Toolbox Essentials Figure 2-17, p. 2-111). The record stores a 0 byte and then the character,
  the same one-byte-in-the-low-byte convention IM uses for a wide character (Text, p. B-57). The version word is 0
  (IM does not give a value).
- **KCHR-5 (not provided)**: only `KCHR` 0, no other keyboards or `KMAP`, `KCAP`, `itlk`, `kcs#`, `kcs4`, `kcs8`
  resources. The Script Manager reads the layout through `itlb` (not provided in this batch).
- **ITL-1 (GUESS)**: `itl0` and `itl1` carry the U.S. conventions IM states (separators, short date 12/3/46, long date
  "Tuesday, December 3, 1946" with `lngDateFmt` 255, minutes and seconds with leading zeros and hours without,
  region verUS). IM does not say which of the flag bits the System file sets for these, so: `currFmt` has all four
  bits (symbol leads, minus sign, trailing zeros, leading integer zero), `timeCycle` is `timeCycle12`, ` AM` and ` PM`
  are padded with a zero byte to 4 bytes, `abbrLen` is 3, `dayLeading0` is 0, and both version words are 1. A
  program that formats a number or a date through `IUDateString`, `IUTimeString` or `NumToString` and compares the
  text with a real System file's may differ in these details. `itl1` has no extension (no abbreviated or extra day
  and month tables, IM Text p. B-32), so abbreviations truncate the names to `abbrLen`.
- **ITL-2 (GUESS)**: the U.S. `itl2` has the built-in sorting behaviour and empty hooks (IM Text pp. B-37, B-43). An empty
  hook must set the condition codes; Technical Note 178 shows the default hook returning EQ ("normal processing"),
  `CMP.W D0,D0; RTS` = $B040 $4E75, which is what the five 4-byte hooks are. The word-selection and line-break tables
  are required (p. B-35) and are NBreakTables. The 12 classes are Table B-6 and the forward word-selection table has
  the 11 states of Table B-7, with Figure B-11's two examples true ("UH-327" selects "UH", "UH-oh." selects
  "UH-oh"). IM gives neither the class table's byte values beyond Table B-6's descriptions nor the transitions, so
  those are Darling's: letters, ligatures and the spacing accents are `letter`, hyphen `midLetter`, apostrophe and
  right single quote `midLetNum`, `$`, pound, yen and currency signs `preNum`, `%`, per mille and cent `postNum`,
  comma and fraction slash `midNum`, period `preMidNum`, space, tab and NUL `blank`, return `cr`, the non-breaking
  space `nonBreak`; every other character is `break`. The backward tables (which IM does not describe state by
  state) and both line-break tables (a word with its trailing blanks, a break after a hyphen, a break after a return)
  are Darling's design. The header fields are `flags1` $80 (the FindWordBreaks format), `flags2` 0 (a 1-byte
  script), version 1, `doBackup` 0 (always process backward) and an auxiliary class table of one zero word. The
  header's version words are 1. IM Text p. B-49 says an action "marks the current offset"; this is read as the
  offset after the current character, the only reading under which Figure B-11's "UH-327" selects "UH", and
  FindWordBreaks (T6e) must use the same reading. The optional type list, class array, case and strip tables (p. B-35) are not written,
  so `CharacterType`, `LowercaseText`, `UppercaseText`, `StripDiacritics` and `UppercaseStripDiacritics` get their
  data from the Pack 6 implementation (T6e) and IM Text Appendix A pp. A-20 to A-23, not from this resource, and
  there is no script run table, so `FindScriptRun` has no data.
- **ITL-3 (GUESS)**: the `itl4` header fields IM does not give values for: version 1, format 0, `numTables` 6 (the six
  named offsets), no reserved data. The token-string copy routine and the extension-fetching routine are code
  resources inside `itl4`; they are not written (offsets 0), so `IntlTokenize` cannot return the normalised strings
  and nothing calls the fetch routine for a 1-byte script.
- **ITL-4 (GUESS)**: the untoken table's index has `lastToken` + 1 = 79 entries, not the 256 of IM's record type, because
  the text says entries run from 0 to `lastToken` and the strings follow the index directly (IM Text p. B-54). Tokens
  that are not fixed (whitespace, alphabetic, numeric, literals, unused codes) point at one shared empty string. The
  1-character forms of the comparison, quote, guillemet, pi, root, sigma, integral, infinity, micro, fraction and
  currency tokens are the Standard Roman characters (Table A-3); `<=`, `>=`, `==`, `:=`, `<>`, `!=` are the 2-character
  tokens.
- **ITL-5 (GUESS)**: the token table (character code to token code): backslash is `tokenBackSlash`, not `tokenEscape`;
  the backtick, line feed, control codes and DEL are `tokenUnknown`; only return ($0D) is `tokenNewLine`; the straight
  quotes are `token2Quote` and `token1Quote`, the curly ones `tokenLeft2Quote` and so on; every Standard Roman letter,
  accented or ligature, is `tokenAlpha`, but the spacing accents (the modifier letters $F6 and $FF, like $F7 to $FE
  and $AB, $AC) are `tokenUnknown`. The number parts table is the U.S. one in IM Text Utilities Tables 5-9 to
  5-12 (quotes `'`, `#` skipping, `0` zero and `^` padding digits, the non-breaking space as leader, `%`, `+`, `-`, `,`,
  `;`, `\`, `.`, `E+` and `E-`); the positive-exponent array for a negative format exponent is `E+`; there are no
  unquoted characters; the whitespace table is blank and tab (IM Text p. B-50).

- **DLOG-1 (GUESS)**: IM prints no rectangle, window kind or item list for the two Standard File templates. A program
  reads them with `GetResource` to centre or place the dialog before it calls the package, and gives up on the call if
  there is no handle. The rectangle of each is `0, 0, 176, 348` (put) and `0, 0, 162, 348` (get), the size of the dialogs that Darling's Standard
  File (`classic_stdfile.c`) puts up; the window kind is `dBoxProc` (1), visible, no close box, refCon 0, an empty
  title. The item list ID is the ID of the template, the convention of the package, but there is no `DITL`: Darling's
  Standard File builds its own items (IM Files, "Standard File Package": the package owns its dialog), so a program that
  calls `GetNewDialog` on these templates gets no dialog. An application that centres the dialog from a real System
  file's rectangle gets a differently sized one here.
- **SYS-1 (not provided)**: the low-memory globals `SysMap`, `SysMapHndl` and `SysResName` (IM Volume I, The Resource
  Manager, p. I-114) are not set: Darling's Resource Manager has no separate System map, the System resources are an
  ordinary file at the bottom of the chain, and the classic layer mirrors `CurMap`, `ResLoad` and `ResErr` only. A program
  that reads `SysMap` reads zero.

## Not provided

- **STR-1**: no `STR#` system strings. Inside Macintosh documents the `STR#` format and `GetIndString` but gives no ID or
  meaning for a System file string list, so any ID here would be invented; a string an application reads through
  an ID of its own (its resources come first in the chain) is unaffected. Add rows here when a traced application
  asks for one (the R1 trap log, rung 4).
- `ICN#`, `SICN` (see ICON-1), `FOND`/`NFNT` fonts, `WDEF`/`MDEF`/`CDEF`/`LDEF`/`PACK`/`snd ` code and sound
  resources, `itlb`, `itlc`, `itlm`, `kcs#`: not in this batch; Darling's Carbon supplies the code behind most of them.
