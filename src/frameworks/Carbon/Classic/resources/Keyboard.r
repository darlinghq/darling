// SPDX-License-Identifier: GPL-3.0-only
// 'KCHR' 0, the U.S. keyboard-layout resource.
//
// Format: IM: Text, Appendix C, "Keyboard-Layout Resource (Type 'KCHR')", pp. C-18 to C-21, Figure C-6: version,
//   a 256-byte table-selection index (the modifier byte of the event record, Table C-2, p. C-6, to a table number),
//   the number of tables, 128-byte tables from virtual key code to character code, then the dead-key records
//   (table number, virtual key code, completion pairs, no-match character).
// Virtual key codes: the U.S. Apple Keyboard II and Extended Keyboard II, Figures C-1 and C-2, p. C-5.
// Character codes: Standard Roman, IM: Text, Appendix A, Tables A-1 to A-3 (pp. A-6 to A-16); the arrow keys,
//   Home, End, Help, Page Up/Down, Enter, Clear, Function keys, Escape and Delete as in Table A-2 (pp. A-7, A-8)
//   and TextEdit Listing 2-6 (p. 2-38); forward delete is $7F (Table A-1).
// Rules from IM: Text, Appendix A, "The U.S. Keyboard-Layout Resource", p. A-19: Shift and Caps Lock are ignored
//   while Command is held; Option-Caps Lock gives what Option gives; where Option is a dead key Option-Shift gives the
//   accent itself; the character after a dead key that cannot take the accent, or a space, gives the accent.
//   Option-P is the pi character (IM: Text p. C-24).
// Tables: 0 plain (also Command with anything), 1 Shift, 2 Caps Lock, 3 Option, 4 Option-Shift, 5 Control. Darling's
//   own, see PROVENANCE.md (KCHR-1 to KCHR-5): Option and Option-Shift give the plain and the shifted character on
//   every key but the five dead keys, space and Option-P; Control gives $01 to $1A for the letters.

data 'KCHR' (0, "US") {
    $"0000"  // version
    /* table-selection index: modifier byte (the high byte of EventRecord.modifiers) to table number.
       bit 0 command, 1 shift, 2 caps lock, 3 option, 4 control, 5-7 the right-hand shift, option, control */
    $"00 00 01 00 02 00 01 00 03 00 04 00 03 00 04 00"  // modifier byte $00-$0F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $10-$1F
    $"01 00 01 00 01 00 01 00 04 00 04 00 04 00 04 00"  // modifier byte $20-$2F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $30-$3F
    $"03 00 04 00 03 00 04 00 03 00 04 00 03 00 04 00"  // modifier byte $40-$4F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $50-$5F
    $"04 00 04 00 04 00 04 00 04 00 04 00 04 00 04 00"  // modifier byte $60-$6F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $70-$7F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $80-$8F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $90-$9F
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $A0-$AF
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $B0-$BF
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $C0-$CF
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $D0-$DF
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $E0-$EF
    $"05 00 05 00 05 00 05 00 05 00 05 00 05 00 05 00"  // modifier byte $F0-$FF
    $"0006"  // number of tables
    /* table 0: no modifier (command, shift and caps lock are folded in here too); one byte per virtual key code, 16 codes per row */
    $"61 73 64 66 68 67 7A 78 63 76 00 62 71 77 65 72"  // key codes 0-15
    $"79 74 31 32 33 34 36 35 3D 39 37 2D 38 30 5D 6F"  // key codes 16-31
    $"75 5B 69 70 0D 6C 6A 27 6B 3B 5C 2C 2F 6E 6D 2E"  // key codes 32-47
    $"09 20 60 08 00 1B 00 00 00 00 00 00 00 00 00 00"  // key codes 48-63
    $"00 2E 00 2A 00 2B 00 1B 00 00 00 2F 03 00 2D 00"  // key codes 64-79
    $"00 3D 30 31 32 33 34 35 36 37 00 38 39 00 00 00"  // key codes 80-95
    $"10 10 10 10 10 10 00 10 00 10 00 10 00 10 00 10"  // key codes 96-111
    $"00 10 05 01 0B 7F 10 04 10 0C 10 1C 1D 1F 1E 00"  // key codes 112-127
    /* table 1: shift; one byte per virtual key code, 16 codes per row */
    $"41 53 44 46 48 47 5A 58 43 56 00 42 51 57 45 52"  // key codes 0-15
    $"59 54 21 40 23 24 5E 25 2B 28 26 5F 2A 29 7D 4F"  // key codes 16-31
    $"55 7B 49 50 0D 4C 4A 22 4B 3A 7C 3C 3F 4E 4D 3E"  // key codes 32-47
    $"09 20 7E 08 00 1B 00 00 00 00 00 00 00 00 00 00"  // key codes 48-63
    $"00 2E 00 2A 00 2B 00 1B 00 00 00 2F 03 00 2D 00"  // key codes 64-79
    $"00 3D 30 31 32 33 34 35 36 37 00 38 39 00 00 00"  // key codes 80-95
    $"10 10 10 10 10 10 00 10 00 10 00 10 00 10 00 10"  // key codes 96-111
    $"00 10 05 01 0B 7F 10 04 10 0C 10 1C 1D 1F 1E 00"  // key codes 112-127
    /* table 2: caps lock; one byte per virtual key code, 16 codes per row */
    $"41 53 44 46 48 47 5A 58 43 56 00 42 51 57 45 52"  // key codes 0-15
    $"59 54 31 32 33 34 36 35 3D 39 37 2D 38 30 5D 4F"  // key codes 16-31
    $"55 5B 49 50 0D 4C 4A 27 4B 3B 5C 2C 2F 4E 4D 2E"  // key codes 32-47
    $"09 20 60 08 00 1B 00 00 00 00 00 00 00 00 00 00"  // key codes 48-63
    $"00 2E 00 2A 00 2B 00 1B 00 00 00 2F 03 00 2D 00"  // key codes 64-79
    $"00 3D 30 31 32 33 34 35 36 37 00 38 39 00 00 00"  // key codes 80-95
    $"10 10 10 10 10 10 00 10 00 10 00 10 00 10 00 10"  // key codes 96-111
    $"00 10 05 01 0B 7F 10 04 10 0C 10 1C 1D 1F 1E 00"  // key codes 112-127
    /* table 3: option (also caps lock + option); not with command; one byte per virtual key code, 16 codes per row */
    $"61 73 64 66 68 67 7A 78 63 76 00 62 71 77 00 72"  // key codes 0-15
    $"79 74 31 32 33 34 36 35 3D 39 37 2D 38 30 5D 6F"  // key codes 16-31
    $"00 5B 00 B9 0D 6C 6A 27 6B 3B 5C 2C 2F 00 6D 2E"  // key codes 32-47
    $"09 CA 00 08 00 1B 00 00 00 00 00 00 00 00 00 00"  // key codes 48-63
    $"00 2E 00 2A 00 2B 00 1B 00 00 00 2F 03 00 2D 00"  // key codes 64-79
    $"00 3D 30 31 32 33 34 35 36 37 00 38 39 00 00 00"  // key codes 80-95
    $"10 10 10 10 10 10 00 10 00 10 00 10 00 10 00 10"  // key codes 96-111
    $"00 10 05 01 0B 7F 10 04 10 0C 10 1C 1D 1F 1E 00"  // key codes 112-127
    /* table 4: option + shift; one byte per virtual key code, 16 codes per row */
    $"41 53 44 46 48 47 5A 58 43 56 00 42 51 57 AB 52"  // key codes 0-15
    $"59 54 21 40 23 24 5E 25 2B 28 26 5F 2A 29 7D 4F"  // key codes 16-31
    $"AC 7B F6 50 0D 4C 4A 22 4B 3A 7C 3C 3F F7 4D 3E"  // key codes 32-47
    $"09 CA 60 08 00 1B 00 00 00 00 00 00 00 00 00 00"  // key codes 48-63
    $"00 2E 00 2A 00 2B 00 1B 00 00 00 2F 03 00 2D 00"  // key codes 64-79
    $"00 3D 30 31 32 33 34 35 36 37 00 38 39 00 00 00"  // key codes 80-95
    $"10 10 10 10 10 10 00 10 00 10 00 10 00 10 00 10"  // key codes 96-111
    $"00 10 05 01 0B 7F 10 04 10 0C 10 1C 1D 1F 1E 00"  // key codes 112-127
    /* table 5: control; one byte per virtual key code, 16 codes per row */
    $"01 13 04 06 08 07 1A 18 03 16 00 02 11 17 05 12"  // key codes 0-15
    $"19 14 31 32 33 34 36 35 3D 39 37 2D 38 30 5D 0F"  // key codes 16-31
    $"15 5B 09 10 0D 0C 0A 27 0B 3B 5C 2C 2F 0E 0D 2E"  // key codes 32-47
    $"09 20 60 08 00 1B 00 00 00 00 00 00 00 00 00 00"  // key codes 48-63
    $"00 2E 00 2A 00 2B 00 1B 00 00 00 2F 03 00 2D 00"  // key codes 64-79
    $"00 3D 30 31 32 33 34 35 36 37 00 38 39 00 00 00"  // key codes 80-95
    $"10 10 10 10 10 10 00 10 00 10 00 10 00 10 00 10"  // key codes 96-111
    $"00 10 05 01 0B 7F 10 04 10 0C 10 1C 1D 1F 1E 00"  // key codes 112-127
    $"0005"  // number of dead-key records
    /* dead key: option-e (table 3, key code 14), acute */
    $"03 0E 000B"  // table number, virtual key code, number of completion records
    $"20 AB 61 87 65 8E 69 92 6F 97 75 9C 41 E7 45 83"  // completer, substitute pairs
    $"49 EA 4F EE 55 F2"  // completer, substitute pairs
    $"00 AB"  // no-match character (acute itself)
    /* dead key: option-i (table 3, key code 34), circumflex */
    $"03 22 000B"  // table number, virtual key code, number of completion records
    $"20 F6 61 89 65 90 69 94 6F 99 75 9E 41 E5 45 E6"  // completer, substitute pairs
    $"49 EB 4F EF 55 F3"  // completer, substitute pairs
    $"00 F6"  // no-match character (circumflex itself)
    /* dead key: option-` (table 3, key code 50), grave */
    $"03 32 000B"  // table number, virtual key code, number of completion records
    $"20 60 61 88 65 8F 69 93 6F 98 75 9D 41 CB 45 E9"  // completer, substitute pairs
    $"49 ED 4F F1 55 F4"  // completer, substitute pairs
    $"00 60"  // no-match character (grave itself)
    /* dead key: option-u (table 3, key code 32), diaeresis */
    $"03 20 000D"  // table number, virtual key code, number of completion records
    $"20 AC 61 8A 65 91 69 95 6F 9A 75 9F 79 D8 41 80"  // completer, substitute pairs
    $"45 E8 49 EC 4F 85 55 86 59 D9"  // completer, substitute pairs
    $"00 AC"  // no-match character (diaeresis itself)
    /* dead key: option-n (table 3, key code 45), tilde */
    $"03 2D 0007"  // table number, virtual key code, number of completion records
    $"20 F7 61 8B 6F 9B 6E 96 41 CC 4F CD 4E 84"  // completer, substitute pairs
    $"00 F7"  // no-match character (tilde itself)
};
