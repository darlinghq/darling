#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
"""The checks of the font menu fixtures (m68k-classic/fontlist1 and ppc-cfm/fixture_fontlist.h).

    check_fontlist.py hidden ALL                     prints a font of the menu that the standard families do not include
    check_fontlist.py check HIDDEN ALL CLASSIC NAMES checks the results of the three runs: without a setting, with the classic fonts (asking for
                                                     HIDDEN), and with the names "HIDDEN, Courier" (asking for Helvetica)

A result is a header (magic 'FLS1', the number of items, the number of the font asked for, the name of that number) and for each item its font
number and its text. The font numbers are those of Inside Macintosh: Text, "Font Family IDs", and table 4-1 there."""
import struct
import sys

CONSTANTS = {"New York": 2, "Geneva": 3, "Monaco": 4, "Venice": 5, "London": 6, "Athens": 7, "San Francisco": 8, "Toronto": 9, "Cairo": 11,
             "Los Angeles": 12, "Times": 20, "Helvetica": 21, "Courier": 22, "Symbol": 23, "Mobile": 24}
STANDARD = set(CONSTANTS) | {"Chicago", "Palatino"}
ALWAYS = {"New York", "Geneva", "Monaco", "Times", "Helvetica", "Courier", "Palatino"}   # installed or with a stand-in
OWN = {"Fixture Own": 3000, "Fixture Old": 200}
bad = []


def pstring(data):
    return data[1:1 + data[0]].decode("mac_roman")


def read(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 72 or data[:4] != b"FLS1":
        print("FAIL: fontlist: %s is no result (%d bytes)" % (path, len(data)))
        sys.exit(1)
    count, number = struct.unpack(">hh", data[4:8])
    if len(data) != 72 + 66 * count:
        print("FAIL: fontlist: %s has %d bytes for %d items" % (path, len(data), count))
        sys.exit(1)
    items = [data[72 + 66 * i:138 + 66 * i] for i in range(count)]
    return number, pstring(data[8:72]), [(pstring(i[2:]), struct.unpack(">h", i[:2])[0]) for i in items]


def check(what, ok, got=""):
    if not ok:
        bad.append("%s: %s" % (what, got))


def system_font(items):
    return {name for name, number in items if number == 0}


def check_menu(run, items):
    names = [name for name, _ in items]
    check(run + ": every font is in the menu once", len(names) == len(set(names)), names)
    check(run + ": the system font is in the menu", len(system_font(items)) == 1, system_font(items))
    for name, number in items:
        want = OWN.get(name, CONSTANTS.get(name))
        check("%s: the number of %s" % (run, name), number == want if want else number == 0 or 1024 <= number <= 16382, number)
    for name in OWN:
        check("%s: the program's own font %s" % (run, name), name in names, names)
    numbers = [number for _, number in items]
    check(run + ": no two fonts have one number", len(numbers) == len(set(numbers)), sorted(numbers))


def main():
    if sys.argv[1] == "hidden":
        for name, number in read(sys.argv[2])[2]:
            if number >= 1024 and name not in STANDARD and name not in OWN and len(name) < 32 and "," not in name:
                print(name)
                return 0
        print("FAIL: fontlist: the system has no font besides the standard ones", file=sys.stderr)
        return 1
    hidden = sys.argv[2]
    runs = [read(p) for p in sys.argv[3:6]]
    for run, result in zip(("all", "classic", "names"), runs):
        check_menu(run, result[2])
    everything = {name for name, _ in runs[0][2]}
    classic = {name for name, _ in runs[1][2]}
    chosen = {name for name, _ in runs[2][2]}
    check("all: Times has its number and name", runs[0][:2] == (20, "Times"), runs[0][:2])
    extra = classic - STANDARD - set(OWN) - system_font(runs[1][2])
    check("classic: only the standard fonts", not extra, sorted(extra))
    check("classic: the standard fonts", ALWAYS <= classic, sorted(ALWAYS - classic))
    check("classic: a font that is not in the menu keeps its number and name", runs[1][:2] == (dict(runs[0][2])[hidden], hidden), runs[1][:2])
    check("names: only the fonts named", chosen - set(OWN) - system_font(runs[2][2]) == {hidden, "Courier"}, sorted(chosen))
    check("names: Helvetica has its number and name", runs[2][:2] == (21, "Helvetica"), runs[2][:2])
    if bad:
        print("FAIL: fontlist")
        for line in bad:
            print("  " + line[:300])
        return 1
    print("PASS: fontlist (%d fonts, %d classic ones)" % (len(everything), len(classic)))
    return 0


sys.exit(main())
