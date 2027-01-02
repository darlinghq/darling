#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Finds the constant string literals with characters that are not ASCII (@"..." and CFSTR("...")) in the sources of the
# ppc slices. GCC, which builds those slices, stores such a literal as an 8-bit string of its UTF-8 bytes, which reads
# back as other characters; these sources must use DARLING_USTR("...") and DARLING_CFSTR("...") of
# src/include/darling-ustring.h instead.
#
#   ppc-nonascii-literals.py [--list <file>]... [<source>...]
#
# A list file names a source on each line (the build writes ppc-sources.txt, the sources of all ppc compiles). Prints
# each such literal as <file>:<line>: <literal> and "<n> non-ASCII literals in <m> files"; exits with 1 when there are
# any. A literal counts as not ASCII when it has a byte above 0x7f, or a \u, \U, \x or octal escape of a character above
# 0x7f.
import argparse
import os
import re
import sys

IDENT = re.compile(rb"[A-Za-z_][A-Za-z0-9_]*")


def read_literal(text, i):
	"""Reads the string literal whose opening quote is at i; returns (end, body) with end just after the closing quote."""
	j = i + 1
	n = len(text)
	while j < n:
		c = text[j]
		if c == 0x5c:  # backslash
			j += 2
			continue
		if c == 0x22 or c == 0x0a:  # closing quote (or an unterminated literal)
			return j + 1, text[i + 1:j]
		j += 1
	return n, text[i + 1:]


def skip_space(text, i):
	n = len(text)
	while i < n and text[i] in b" \t\r\n":
		i += 1
	return i


def read_pieces(text, i):
	"""Reads the literal at i and the literals that directly follow it (concatenated with it: "..." and, in
	Objective-C, @"...")."""
	end, body = read_literal(text, i)
	bodies = [body]
	while True:
		k = skip_space(text, end)
		if k + 1 < len(text) and text[k] == 0x40 and text[k + 1] == 0x22:
			k += 1
		if k < len(text) and text[k] == 0x22:
			end, body = read_literal(text, k)
			bodies.append(body)
		else:
			return end, bodies


ESCAPE = re.compile(rb"\\(u[0-9A-Fa-f]{4}|U[0-9A-Fa-f]{8}|x[0-9A-Fa-f]+|[0-7]{1,3}|.)", re.S)


def not_ascii(body):
	if any(b > 0x7f for b in body):
		return True
	for m in ESCAPE.finditer(body):
		e = m.group(1)
		if e[:1] in (b"u", b"U"):
			return True
		if e[:1] == b"x" and int(e[1:], 16) > 0x7f:
			return True
		if e[:1] in (b"0", b"1", b"2", b"3", b"4", b"5", b"6", b"7") and int(e, 8) > 0x7f:
			return True
	return False


def scan(path):
	"""Yields (line, literal) for each non-ASCII @"..." or CFSTR("...") literal outside comments."""
	with open(path, "rb") as f:
		text = f.read()
	i = 0
	n = len(text)
	while i < n:
		c = text[i]
		if c == 0x2f and text[i + 1:i + 2] == b"/":  # line comment
			j = text.find(b"\n", i)
			i = n if j < 0 else j
		elif c == 0x2f and text[i + 1:i + 2] == b"*":  # block comment
			j = text.find(b"*/", i + 2)
			i = n if j < 0 else j + 2
		elif c == 0x27:  # character literal
			j = i + 1
			while j < n and text[j] not in (0x27, 0x0a):
				j += 2 if text[j] == 0x5c else 1
			i = j + 1
		elif c == 0x22:  # a plain string literal
			i, _ = read_literal(text, i)
		elif c == 0x40 and text[i + 1:i + 2] == b'"':  # @"..."
			start = i
			end, bodies = read_pieces(text, i + 1)
			if any(not_ascii(b) for b in bodies):
				yield text.count(b"\n", 0, start) + 1, text[start:end]
			i = end
		else:
			m = IDENT.match(text, i)
			if m and (i == 0 or not (chr(text[i - 1]).isalnum() or text[i - 1] == 0x5f)):
				i = m.end()
				if m.group(0) == b"CFSTR":
					k = skip_space(text, i)
					if k < n and text[k] == 0x28:
						k = skip_space(text, k + 1)
						if k < n and text[k] == 0x22:
							end, bodies = read_pieces(text, k)
							if any(not_ascii(b) for b in bodies):
								yield text.count(b"\n", 0, m.start()) + 1, text[m.start():end] + b")"
							i = end
			else:
				i += 1


def main():
	parser = argparse.ArgumentParser(description="Finds non-ASCII constant string literals in ppc sources")
	parser.add_argument("--list", action="append", default=[], help="a file naming a source on each line")
	parser.add_argument("sources", nargs="*")
	args = parser.parse_args()
	sources = list(args.sources)
	for name in args.list:
		with open(name) as f:
			sources.extend(line.strip() for line in f if line.strip())
	seen = set()
	count = 0
	files = 0
	for path in sources:
		if path in seen:
			continue
		seen.add(path)
		if not os.path.isfile(path):
			print(f"{path}: missing", file=sys.stderr)
			continue
		found = list(scan(path))
		if found:
			files += 1
		for line, literal in found:
			count += 1
			print(f"{path}:{line}: {literal.decode('utf-8', 'replace')}")
	print(f"{count} non-ASCII literals in {files} files ({len(seen)} sources checked)")
	if count:
		print("Use DARLING_USTR(\"...\") and DARLING_CFSTR(\"...\") of src/include/darling-ustring.h for them.")
	return 1 if count else 0


if __name__ == "__main__":
	sys.exit(main())
