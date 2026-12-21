# CoreEmoji provenance

Clean-room implementation of the CoreEmoji export surface. No Apple binary, private header, dump,
disassembly or strings table was read. Sources used:

- Export names: the 47 `_CEM*` symbol names listed in the Xcode SDK's public text stub
  (`CoreEmoji.tbd`), names only.
- Behaviour: Unicode Technical Standard #51 (Unicode Emoji), <https://www.unicode.org/reports/tr51/>.
- Data: `emoji-data.txt`, Unicode 18.0.0 (2026-01-30),
  <https://unicode.org/Public/UCD/latest/ucd/emoji/emoji-data.txt>.
  Copyright Unicode, Inc. Licence: Unicode License v3 (<https://www.unicode.org/license.txt>).
  Licence text: `src/UNICODE-LICENSE.txt` (vendored from the URL above).
  Use: the code point ranges and the four properties Emoji, Emoji_Presentation, Emoji_Modifier,
  Emoji_Modifier_Base are transformed by
  `tools/gen-emoji-data.py` into `src/CEMEmojiData.inc` (a derived table; regenerate with the
  script).

The framework's own resource files (`emoji.dat`, `emoji.bitmap` and the other `.dat` files) were not
opened and are not part of this repository; they are named here only so they are not confused with
the generated table.

## Signatures

The SDK stub gives export names only. Open-source upstreams were searched for declarations of the
nine functions that an earlier revision implemented (`CEMLongCharacterIsEmoji`,
`CEMCreateEmojiCharacterSet`, `CEMGetSharedEmojiCharacterSet`, `CEMStringContainsEmoji`,
`CEMStringIsSingleEmoji`, `CEMCreateStringByStrippingEmojiCharacters`,
`CEMEmojiTokenCreateWithString`, `CEMEmojiTokenCreateWithLongCharacter`, `CEMEmojiTokenGetString`):
GitHub code search 2026-12-21, including `repo:WebKit/WebKit` and `repo:chromium/chromium`. No
declaration was found in any permitted source (hits were only SDK stubs and dumps, which were not
read), so all 47 exports are placeholders that log once and return 0/NULL, and the public header
declares nothing. The earlier implementation is in git history (commit 97d168cde).

## Internal matcher

`CEMCoreMatchSequence` (`src/CEMCore.c`) is kept as unwired internal code, ready for use once probe
data fixes the exports' behaviour. It follows UTS #51: `emoji_zwj_element` is any
Emoji-property character, optionally with VS16 or a modifier; a following VS15 means text style.
`CEMCoreIsEmoji` is the plain Emoji property, which includes `#`, `*` and `0-9`; the matcher
accepts those only as keycap bases (or as ZWJ elements, per the grammar).

## Probe data needed

- Signatures, return values and NULL behaviour of all 47 exports.
- Whether macOS counts bare digits, `#` and `*` as emoji in the character-level and string-level
  queries, and in the shared character set.
- Whether text-default characters (for example U+00A9 without VS16) count as emoji in
  `CEMStringContainsEmoji` and `CEMStringIsSingleEmoji`.
- Handling of lone regional indicators, unterminated tag sequences, FE0E and unpaired surrogates
  when stripping.
