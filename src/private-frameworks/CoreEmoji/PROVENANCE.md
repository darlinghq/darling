# CoreEmoji provenance

Clean-room implementation of the CoreEmoji export surface. No Apple binary, private header, dump,
disassembly or strings table was read. Sources used:

- Export names: the 47 `_CEM*` symbol names listed in the Xcode SDK's public text stub
  (`CoreEmoji.tbd`), names only.

The framework's own resource files (`emoji.dat`, `emoji.bitmap` and the other `.dat` files) were not
opened and are not part of this repository.

## Signatures

The SDK stub gives export names only. Open-source upstreams were searched for declarations of the
nine functions that an earlier revision implemented (`CEMLongCharacterIsEmoji`,
`CEMCreateEmojiCharacterSet`, `CEMGetSharedEmojiCharacterSet`, `CEMStringContainsEmoji`,
`CEMStringIsSingleEmoji`, `CEMCreateStringByStrippingEmojiCharacters`,
`CEMEmojiTokenCreateWithString`, `CEMEmojiTokenCreateWithLongCharacter`, `CEMEmojiTokenGetString`):
GitHub code search 2026-12-21, including `repo:WebKit/WebKit` and `repo:chromium/chromium`. No
declaration was found in any permitted source (hits were only SDK stubs and dumps, which were not
read), so all 47 exports are placeholders that return NULL (log with STUB_VERBOSE), and the public header
declares nothing. The earlier implementation and a UTS #51 sequence matcher are in git history (97d168cde, edc507215).

## Probe data needed

- Signatures, return values and NULL behaviour of all 47 exports.
- Whether macOS counts bare digits, `#` and `*` as emoji in the character-level and string-level
  queries, and in the shared character set.
- Whether text-default characters (for example U+00A9 without VS16) count as emoji in
  `CEMStringContainsEmoji` and `CEMStringIsSingleEmoji`.
- Handling of lone regional indicators, unterminated tag sequences, FE0E and unpaired surrogates
  when stripping.
