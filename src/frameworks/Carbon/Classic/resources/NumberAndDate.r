// SPDX-License-Identifier: GPL-3.0-only
// 'itl0' 0 and 'itl1' 0, the U.S. numeric-format and long-date-format resources.
//
// Format: IM: Text, Appendix B, "Numeric-Format Resource (Type 'itl0')", pp. B-22 to B-27 (the Intl0Rec, 32 bytes) and
//   "Long-Date-Format Resource (Type 'itl1')", pp. B-28 to B-31 (the Intl1Rec, 332 bytes; the localRtn field holds
//   a single RTS, $4E75, in an unextended resource, p. B-32, so there is no extension).
// Values: the U.S. conventions IM states (a period decimal point and comma thousands separator, p. B-24; the semicolon
//   list separator, p. B-24; the short date 12/3/46 and the long date "Tuesday, December 3, 1946", pp. B-22, B-28; the
//   currency format $3.00, -0.45, p. B-25; the time 9:15 and 11:15:05, p. B-26; region code verUS = 0, Script Manager
//   p. 6-57). Which flag bits are set for the rest (currFmt's leading zero, ' AM'/' PM', timeCycle12, abbrLen 3) is
//   Darling's own choice, see PROVENANCE.md (ITL-1).

data 'itl0' (0, "US numeric format") {
    $"2E"  // decimalPt '.'
    $"2C"  // thousSep ','
    $"3B"  // listSep ';'
    $"24 00 00"  // currSym1-3 '$'
    $"F0"  // currFmt: lead symbol, minus sign, trailing zeros, leading zero
    $"00"  // dateOrder mdy
    $"00"  // shrtDateFmt: no century, no leading zeros
    $"2F"  // dateSep '/'
    $"FF"  // timeCycle: timeCycle12
    $"60"  // timeFmt: leading zero in minutes and seconds
    $"20 41 4D 00"  // mornStr ' AM'
    $"20 50 4D 00"  // eveStr ' PM'
    $"3A"  // timeSep ':'
    $"00 00 00 00 00 00 00 00"  // time1Suff-time8Suff: none
    $"00"  // metricSys: not metric
    $"00 01"  // intl0Vers: region verUS (0), version 1
};

data 'itl1' (0, "US long date format") {
    $"06 53 75 6E 64 61 79 00 00 00 00 00 00 00 00 00"  // Str15 Sunday
    $"06 4D 6F 6E 64 61 79 00 00 00 00 00 00 00 00 00"  // Str15 Monday
    $"07 54 75 65 73 64 61 79 00 00 00 00 00 00 00 00"  // Str15 Tuesday
    $"09 57 65 64 6E 65 73 64 61 79 00 00 00 00 00 00"  // Str15 Wednesday
    $"08 54 68 75 72 73 64 61 79 00 00 00 00 00 00 00"  // Str15 Thursday
    $"06 46 72 69 64 61 79 00 00 00 00 00 00 00 00 00"  // Str15 Friday
    $"08 53 61 74 75 72 64 61 79 00 00 00 00 00 00 00"  // Str15 Saturday
    $"07 4A 61 6E 75 61 72 79 00 00 00 00 00 00 00 00"  // Str15 January
    $"08 46 65 62 72 75 61 72 79 00 00 00 00 00 00 00"  // Str15 February
    $"05 4D 61 72 63 68 00 00 00 00 00 00 00 00 00 00"  // Str15 March
    $"05 41 70 72 69 6C 00 00 00 00 00 00 00 00 00 00"  // Str15 April
    $"03 4D 61 79 00 00 00 00 00 00 00 00 00 00 00 00"  // Str15 May
    $"04 4A 75 6E 65 00 00 00 00 00 00 00 00 00 00 00"  // Str15 June
    $"04 4A 75 6C 79 00 00 00 00 00 00 00 00 00 00 00"  // Str15 July
    $"06 41 75 67 75 73 74 00 00 00 00 00 00 00 00 00"  // Str15 August
    $"09 53 65 70 74 65 6D 62 65 72 00 00 00 00 00 00"  // Str15 September
    $"07 4F 63 74 6F 62 65 72 00 00 00 00 00 00 00 00"  // Str15 October
    $"08 4E 6F 76 65 6D 62 65 72 00 00 00 00 00 00 00"  // Str15 November
    $"08 44 65 63 65 6D 62 65 72 00 00 00 00 00 00 00"  // Str15 December
    $"00"  // suppressDay: nothing suppressed
    $"FF"  // lngDateFmt: 255, st0 weekday st1 month st2 day st3 year st4
    $"00"  // dayLeading0: no
    $"03"  // abbrLen
    $"00 00 00 00"  // st0 ''
    $"2C 20 00 00"  // st1 ', '
    $"20 00 00 00"  // st2 ' '
    $"2C 20 00 00"  // st3 ', '
    $"00 00 00 00"  // st4 ''
    $"00 01"  // intl1Vers: region verUS (0), version 1
    $"4E75"  // localRtn: a single RTS, an unextended itl1
};
