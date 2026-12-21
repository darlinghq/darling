# CoreEmoji provenance

Clean-room implementation of the CoreEmoji export surface. No Apple binary, private header, dump,
disassembly or strings table was read. Sources used:

- Export names: the 47 `_CEM*` symbol names listed in the Xcode SDK's public text stub
  (`CoreEmoji.tbd`), names only.
- Behaviour: Unicode Technical Standard #51 (Unicode Emoji), <https://www.unicode.org/reports/tr51/>.
- Data: `emoji-data.txt`, Unicode 18.0.0 (2026-01-30),
  <https://unicode.org/Public/UCD/latest/ucd/emoji/emoji-data.txt>.
  Copyright Unicode, Inc. Licence: Unicode License v3 (<https://www.unicode.org/license.txt>).
  Use: the code point ranges and the six properties Emoji, Emoji_Presentation, Emoji_Modifier,
  Emoji_Modifier_Base, Emoji_Component, Extended_Pictographic are transformed by
  `tools/gen-emoji-data.py` into `src/CEMEmojiData.inc` (a derived table; regenerate with the
  script).

The framework's own resource files (`emoji.dat`, `emoji.bitmap` and the other `.dat` files) were not
opened and are not part of this repository; they are named here only so they are not confused with
the generated table.
