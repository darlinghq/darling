# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel
#
# Checks iigs_calls.tsv and makes the C table that iigs_dispatch.c includes.

import csv
import re
import sys

FAMILIES = ("tool", "os")
STACK_BYTES = 128  # of iigs_dispatch_result


def row_of(row):
	family, name = row["family"], row["name"]
	if not re.fullmatch("[0-9A-F]{4}", row["number"] or ""):
		raise ValueError("bad number")
	number = int(row["number"], 16)
	if family not in FAMILIES or not re.fullmatch("[A-Za-z_][A-Za-z_0-9]*", name or "") or not row["document"]:
		raise ValueError("bad family, name or document")
	system = family == "os"
	if (number >> 8 not in (0, 0x20) if system else not number >> 8) or not number & 255:
		raise ValueError("not a number of this family")
	result = int(row["result_bytes"])
	parameters = [] if row["parameter_bytes"] == "-" else [int(size) for size in row["parameter_bytes"].split(",")]
	if result not in range(0, 17, 2) or len(parameters) > 32 or any(size not in ((2, 4, 8) if system else (2, 4)) for size in parameters):
		raise ValueError("bad sizes")
	if system and result:
		raise ValueError("an operating system call has no result on the stack")
	if result + sum(parameters) > STACK_BYTES:
		raise ValueError("more parameters than a dispatcher records")
	return FAMILIES.index(family), number, name, result, parameters


def main(source, output):
	calls = {}
	with open(source, newline="") as stream:
		for row in csv.DictReader((line for line in stream if not line.startswith("#")), delimiter="\t"):
			try:
				family, number, *rest = row_of(row)
				if (family, number) in calls:
					raise ValueError("a number that is already there")
			except (TypeError, ValueError) as error:
				sys.exit(f"{source}: {row['number']} {row['name']}: {error}")
			calls[family, number] = rest
	with open(output, "w") as stream:
		for (family, number), (name, result, parameters) in sorted(calls.items()):
			sizes = ", ".join(map(str, parameters)) or "0"
			stream.write(f'\t{{ IIGS_CALL_{FAMILIES[family].upper()}, 0x{number:04x}, "{name}", '
				f"{result}, {len(parameters)}, {{ {sizes} }} }},\n")


if __name__ == "__main__":
	main(*sys.argv[1:])
